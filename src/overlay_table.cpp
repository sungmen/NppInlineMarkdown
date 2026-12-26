// SPDX-License-Identifier: GPL-3.0-or-later
// Tables in the overlay: drawn as a grid with fitted column widths.
#include <algorithm>
#include <numeric>

#include "markdown.h"
#include "overlay.h"
#include "theme.h"

namespace overlay {

namespace grid {

constexpr Sci_Position kMaxRows = 2000;  // longer tables are not rendered
constexpr Sci_Position kMaxListSearch = 200;  // how far above a table to look for the list containing it

}  // namespace grid

Overlay::CellText Overlay::BuildCell(const std::string& line, const table::Cell& cell, bool header) const {
    std::string styles;
    markdown::StyleInline(std::string_view(line).substr(cell.begin, cell.end - cell.begin), styles, *references_);
    return BuildText(line, cell, styles, header, true);
}

// Column where the text of the list containing the line starts, or 0 outside a list
size_t Overlay::ListContent(Sci_Position line) const {
    const size_t indent = table::Indent(LineText(line));
    if (indent == 0) return 0;
    for (Sci_Position l = line - 1; l >= 0 && line - l <= grid::kMaxListSearch; --l) {
        const std::string text = LineText(l);
        if (table::IsBlank(text)) continue;
        const size_t content = table::ListContent(text);
        if (content != std::string_view::npos && content <= indent) return content;
        if (table::Indent(text) == 0) return 0;
    }
    return 0;
}

const Overlay::Table* Overlay::Find(Sci_Position line) {
    auto it = tables_.upper_bound(line);
    if (it != tables_.begin() && line <= std::prev(it)->second.last) return &std::prev(it)->second;
    const auto isPlain = [&](Sci_Position l) {
        const auto next = plain_.upper_bound(l);
        return next != plain_.begin() && l <= std::prev(next)->second;
    };
    if (isPlain(line) || !table::IsRow(LineText(line))) return nullptr;

    // Read again from the start of the run of lines that could belong to one table.
    Sci_Position start = line;
    while (start > 0 && line - start < grid::kMaxRows && !isPlain(start - 1) && table::IsRow(LineText(start - 1))) --start;
    const Sci_Position count = Sci(SCI_GETLINECOUNT);
    const auto outsideBlock = [&](Sci_Position l) {
        return l < 0 || (Sci(SCI_GETLINESTATE, l) & markdown::ModeMask) == markdown::None;
    };
    for (Sci_Position h = start; h <= line && h + 1 < count; ++h) {
        if (!outsideBlock(h - 1) || !outsideBlock(h)) continue;
        Table t;
        const std::string delimiter = LineText(h + 1);
        if (!table::ParseDelimiter(delimiter, t.aligns)) continue;
        const std::string header = LineText(h);
        const size_t content = ListContent(h);
        if (!table::IsRowAt(header, content) || !table::IsRowAt(delimiter, content) ||
            table::Split(header).size() != t.aligns.size())
            continue;
        t.first = h;
        t.indent = header.find_first_not_of(" \t");
        t.last = h + 1;
        while (t.last + 1 < count && t.last - h <= grid::kMaxRows && table::IsRowAt(LineText(t.last + 1), content)) ++t.last;
        if (t.last - h > grid::kMaxRows) break;
        if (line > t.last) {
            h = start = t.last;
            ++start;
            continue;
        }
        Measure(t);
        return &(tables_[h] = std::move(t));
    }
    plain_[start] = line;
    return nullptr;
}

void Overlay::Measure(Table& t) {
    // As in GFM, the header decides the number of columns: missing cells are empty and extra cells are not shown.
    const size_t columns = t.aligns.size();
    for (Sci_Position l = t.first; l <= t.last; ++l) {
        Row row;
        if (l != t.first + 1) {
            const std::string text = LineText(l);
            for (const auto& cell : table::Split(text))
                if (row.size() < columns) row.push_back(BuildCell(text, cell, l == t.first));
        }
        t.rows.push_back(std::move(row));
    }
    t.widths.assign(columns, pad_ * 4);
    for (const Row& row : t.rows)
        for (size_t c = 0; c < row.size(); ++c) t.widths[c] = std::max(t.widths[c], row[c].width + pad_ * 2);
}

// With word wrap there is no horizontal scrolling, so fit the table to the window.
// Columns narrower than an equal share stay as they are; the others share the remaining width in proportion to their content.
std::vector<int> Overlay::FitWidths(const Table& t, int available) const {
    std::vector<int> widths = t.widths;
    if (Sci(SCI_GETWRAPMODE) == SC_WRAP_NONE || std::accumulate(widths.begin(), widths.end(), 0) <= available)
        return widths;
    const int fair = available / static_cast<int>(widths.size());
    int room = available, total = 0;
    for (const int w : widths) (w <= fair ? room : total) += w <= fair ? -w : w;
    for (int& w : widths)
        if (w > fair) w = std::max(pad_ * 4, MulDiv(w, room, total));
    return widths;
}

Overlay::Placement Overlay::Place(const DrawnRow& row, size_t c, const CellText& cell) const {
    const int left = row.bars[c] + pad_, room = row.bars[c + 1] - pad_ - left - cell.width;
    const auto height = static_cast<float>(row.bottom - row.top);
    const bool wrap = room < 0;  // the columns were narrowed because of word wrap
    cell.layout->SetWordWrapping(wrap ? DWRITE_WORD_WRAPPING_CHARACTER : DWRITE_WORD_WRAPPING_NO_WRAP);
    Placement out;
    float used = 0;
    for (;; out.scale -= 0.05f) {
        cell.layout->SetMaxWidth(wrap ? std::max(1, room + cell.width) / out.scale : 1e5f);
        DWRITE_TEXT_METRICS metrics{};
        cell.layout->GetMetrics(&metrics);
        used = static_cast<float>(lineHeight_) * static_cast<float>(metrics.lineCount) * out.scale;
        if (!wrap || used <= height || out.scale < 0.5f) break;
    }
    const auto align = row.table->aligns[c];
    const int indent = wrap || align == table::Align::Left ? 0 : align == table::Align::Right ? room : room / 2;
    out.x = static_cast<float>(left + indent);
    out.y = static_cast<float>(row.top + static_cast<int>(std::max(0.f, height - used) / 2));
    return out;
}

void Overlay::LayoutRow(Sci_Position line) {
    const Table* t = Find(line);
    if (!t || IsSource(line) || !Sci(SCI_GETLINEVISIBLE, line)) return;
    DrawnRow row;
    row.line = line;
    row.table = t;
    row.top = static_cast<int>(Sci(SCI_POINTYFROMPOSITION, 0, Sci(SCI_POSITIONFROMLINE, line)));
    row.bottom = row.top + lineHeight_ * static_cast<int>(Sci(SCI_WRAPCOUNT, line));
    row.left = static_cast<int>(Sci(SCI_POINTXFROMPOSITION, 0,
                                    Sci(SCI_POSITIONFROMLINE, t->first) + static_cast<sptr_t>(t->indent)));
    // The row with the caret has no lines above or below it. The delimiter's line is inside its own row, so always draw it.
    const bool delimiter = line == t->first + 1;
    row.topBorder = line == t->first || delimiter || (line > t->first + 2 && !IsSource(line - 1));
    row.bottomBorder = line == t->last && !delimiter;
    int x = row.left;
    row.bars.push_back(x);
    for (const int w : FitWidths(*t, size_.cx - row.left - stroke_)) row.bars.push_back(x += w);
    drawn_.push_back(std::move(row));
}

void Overlay::DrawRow(const DrawnRow& row) {
    const Table& t = *row.table;
    const auto bg = static_cast<COLORREF>(Sci(SCI_STYLEGETBACK, STYLE_DEFAULT));
    const auto fg = static_cast<COLORREF>(Sci(SCI_STYLEGETFORE, STYLE_DEFAULT));
    const bool header = row.line == t.first, delimiter = row.line == t.first + 1;
    const auto fill = [&](int l, int top, int r, int b, COLORREF color) {
        Fill(static_cast<float>(l), static_cast<float>(top), static_cast<float>(r), static_cast<float>(b), color);
    };
    const int right = row.bars.back() + stroke_;
    fill(clipLeft_, row.top, size_.cx, row.bottom, bg);
    if (header) fill(row.left, row.top, right, row.bottom, theme::Mix(bg, fg, 7));

    const Row& cells = t.rows[static_cast<size_t>(row.line - t.first)];
    for (size_t c = 0; c < cells.size(); ++c) {
        const CellText& cell = cells[c];
        if (!cell.layout) continue;
        DrawContent(cell, Place(row, c, cell),
                    D2D1::RectF(static_cast<float>(row.bars[c] + stroke_), static_cast<float>(row.top),
                                static_cast<float>(row.bars[c + 1]), static_cast<float>(row.bottom)), bg);
    }

    const int middle = (row.top + row.bottom) / 2;
    const bool closesTable = delimiter && row.line == t.last;
    for (const int x : row.bars) fill(x, row.top, x + stroke_, closesTable ? middle : row.bottom, lineColor_);
    if (row.topBorder) {
        const int y = delimiter ? middle : row.top;
        fill(row.left, y, right, y + stroke_, lineColor_);
    }
    if (row.bottomBorder) fill(row.left, row.bottom - stroke_, right, row.bottom, lineColor_);
}

// Finds the source position if a rendered row or a border was clicked. Leaves everything else to Scintilla.
bool Overlay::HitTable(POINT pt, Sci_Position& pos) {
    const int slack = 3 * stroke_;
    const auto inside = [&](const DrawnRow& r) { return pt.x >= r.left && pt.x <= r.bars.back() + stroke_; };
    for (const DrawnRow& r : drawn_) {
        if (!inside(r)) continue;
        // A top line leads to the row below it, and the bottom line to the line right after the table.
        if (r.topBorder && r.line != r.table->first + 1 && pt.y >= r.top - slack && pt.y < r.top) {
            pt.y = r.top;
            break;
        }
        if (r.bottomBorder && pt.y >= r.bottom - slack - stroke_ && pt.y < r.bottom + slack &&
            r.line + 1 < Sci(SCI_GETLINECOUNT)) {
            pos = Sci(SCI_POSITIONFROMLINE, r.line + 1);
            return true;
        }
    }
    for (const DrawnRow& r : drawn_) {
        if (pt.y < r.top || pt.y >= r.bottom) continue;
        const Sci_Position start = Sci(SCI_POSITIONFROMLINE, r.line);
        pos = Sci(SCI_POSITIONFROMPOINT, pt.x, pt.y);
        const Row& cells = r.table->rows[static_cast<size_t>(r.line - r.table->first)];
        if (cells.empty()) return true;  // delimiter row
        size_t c = 0;
        while (c + 1 < r.bars.size() && pt.x >= r.bars[c + 1]) ++c;
        if (c >= cells.size()) {
            pos = Sci(SCI_GETLINEENDPOSITION, r.line);
            return true;
        }
        const CellText& cell = cells[c];
        if (!cell.layout) {
            pos = start + static_cast<Sci_Position>(std::min(cell.source.rawBegin + 1, cell.source.rawEnd));
            return true;
        }
        pos = start + PositionAt(cell, Place(r, c, cell), pt);
        return true;
    }
    return false;
}

// Backspace at the very start of the line below a table deletes the '|' that closes the last row instead of joining the lines.
bool Overlay::OnBackspace() {
    if (!Sci(SCI_GETSELECTIONEMPTY) || Sci(SCI_GETSELECTIONS) != 1 || Sci(SCI_GETREADONLY) || Sci(SCI_AUTOCACTIVE))
        return false;
    const Sci_Position pos = Sci(SCI_GETCURRENTPOS), line = Sci(SCI_LINEFROMPOSITION, pos);
    if (line == 0 || pos != Sci(SCI_POSITIONFROMLINE, line)) return false;
    const Table* t = Find(line - 1);
    if (!t || t->last != line - 1 || t->last == t->first + 1) return false;
    const size_t bar = table::ClosingBar(LineText(line - 1));
    if (bar == std::string_view::npos) return false;
    const Sci_Position at = Sci(SCI_POSITIONFROMLINE, line - 1) + static_cast<Sci_Position>(bar);
    Sci(SCI_DELETERANGE, at, 1);
    Sci(SCI_GOTOPOS, at);
    return true;
}

}  // namespace overlay
