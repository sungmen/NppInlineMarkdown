// SPDX-License-Identifier: GPL-3.0-or-later
// Tables in the overlay: drawn as a grid with fitted column widths.
#include <algorithm>
#include <cmath>
#include <numeric>

#include "markdown/markdown.h"
#include "markdown/table.h"
#include "markdown/text.h"
#include "overlay/overlay.h"
#include "settings/theme.h"

namespace overlay {

namespace {

constexpr Sci_Position kMaxRows = 2000;  // longer tables are not rendered

}  // namespace

Overlay::CellText Overlay::BuildCell(const std::string& line, const markdown::table::Cell& cell, bool header, bool source) const {
    std::string styles;
    markdown::text::StyleInline(std::string_view(line).substr(cell.begin, cell.end - cell.begin), styles, *references_, source);
    return BuildText(line, cell, styles, header, !source);
}

int Overlay::State(Sci_Position line) const {
    const Sci_Position styled = editor_(SCI_GETENDSTYLED), next = line + 1;
    if (next < editor_(SCI_GETLINECOUNT) ? styled < editor_(SCI_POSITIONFROMLINE, next) : styled < editor_(SCI_GETLENGTH)) {
        // Style some more lines at the same time, because the lines of a table are asked for one after another.
        const Sci_Position last = std::min<Sci_Position>(line + 100, editor_(SCI_GETLINECOUNT) - 1);
        editor_(SCI_COLOURISE, styled, editor_(SCI_GETLINEENDPOSITION, last));
    }
    return editor_.LineState(line);
}

const Overlay::Table* Overlay::Find(Sci_Position line) {
    if (!markdown::IsTable(State(line))) return nullptr;
    auto it = tables_.upper_bound(line);
    if (it != tables_.begin() && line <= std::prev(it)->second.last) return &std::prev(it)->second;

    Table t;
    t.first = line;
    while (!(State(t.first) & markdown::TableHeader)) {
        if (t.first == 0 || line - t.first > kMaxRows || !markdown::IsTable(State(t.first - 1))) return nullptr;
        --t.first;
    }
    const auto goesOn = [&](Sci_Position l) {
        const int state = State(l);
        return markdown::IsTable(state) && !(state & markdown::TableHeader);
    };
    const Sci_Position count = editor_(SCI_GETLINECOUNT);
    for (t.last = t.first; t.last + 1 < count && goesOn(t.last + 1); ++t.last)
        if (t.last - t.first > kMaxRows) return nullptr;
    if (t.last == t.first) return nullptr;
    const std::string delimiter = editor_.LineText(t.first + 1);
    if (!markdown::table::ParseDelimiter(std::string_view(delimiter).substr(markdown::table::TableBegin(delimiter, State(t.first + 1))), t.aligns)) return nullptr;
    t.begin = markdown::table::TableBegin(editor_.LineText(t.first), State(t.first));
    Measure(t);
    return &(tables_[t.first] = std::move(t));
}

void Overlay::Measure(Table& t) {
    // As in GFM, the header decides the number of columns: missing cells are empty and extra cells are not shown.
    const size_t columns = t.aligns.size();
    for (Sci_Position l = t.first; l <= t.last; ++l) {
        Row row;
        if (l != t.first + 1) {
            const std::string text = editor_.LineText(l);
            const size_t begin = markdown::table::TableBegin(text, State(l));
            for (markdown::table::Cell cell : markdown::table::Split(std::string_view(text).substr(begin))) {
                if (row.size() == columns) break;
                for (size_t* p : {&cell.rawBegin, &cell.rawEnd, &cell.begin, &cell.end}) *p += begin;
                row.push_back(BuildCell(text, cell, l == t.first, false));
            }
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
    if (edited_.table == &t && edited_.column >= 0) {
        int& width = widths[static_cast<size_t>(edited_.column)];
        width = std::max(width, edited_.text.width + pad_ * 2 + stroke_);  // with room for the caret
    }
    if (editor_(SCI_GETWRAPMODE) == SC_WRAP_NONE || std::accumulate(widths.begin(), widths.end(), 0) <= available)
        return widths;
    const int fair = available / static_cast<int>(widths.size());
    int room = available, total = 0;
    for (const int w : widths) (w <= fair ? room : total) += w <= fair ? -w : w;
    for (int& w : widths)
        if (w > fair) w = std::max(pad_ * 4, MulDiv(w, room, total));
    return widths;
}

// Which cell has all of these positions of a row: its index, or kBefore or kAfter if they are outside the cells.
// kElsewhere if they are in several cells or in one that is not shown.
int Overlay::CellAt(const Table& t, Sci_Position line, size_t from, size_t to) const {
    const Row& cells = t.rows[static_cast<size_t>(line - t.first)];
    for (size_t c = 0; c < cells.size(); ++c)
        if (from >= cells[c].source.rawBegin && to <= cells[c].source.rawEnd) return static_cast<int>(c);
    if (from != to || cells.empty()) return kElsewhere;
    if (to < cells[0].source.rawBegin) return kBefore;
    const std::string text = editor_.LineText(line);
    return from > cells.back().source.rawEnd && text.find_first_not_of(" \t\r\n", cells.back().source.rawEnd + 1) == std::string::npos ? kAfter : kElsewhere;
}

// Where the caret goes in an empty cell, or else where the content of the cell starts
static size_t Home(const markdown::table::Cell& cell) {
    return cell.begin < cell.end ? cell.begin : std::min(cell.rawBegin + 1, cell.rawEnd);
}
static size_t End(const markdown::table::Cell& cell) { return cell.begin < cell.end ? cell.end : Home(cell); }

// Finds the row with the caret and builds the source of its cell. Called before the rows of the table are laid out.
void Overlay::FindEdited(const Table& t) {
    if (edited_.table == &t) return;
    size_t from = 0, to = 0;
    const Sci_Position line = editor_(SCI_LINEFROMPOSITION, static_cast<uptr_t>(editor_(SCI_GETCURRENTPOS)));
    if (line < t.first || line > t.last || line == t.first + 1 || !IsEdited(line, from, to)) return;
    const int column = CellAt(t, line, from, to);
    if (column == kElsewhere) return;
    edited_ = {&t, line, column, {}};
    if (column < 0) return;
    // Spaces around the content count as far as the caret is in them.
    markdown::table::Cell cell = t.rows[static_cast<size_t>(line - t.first)][static_cast<size_t>(column)].source;
    if (cell.begin >= cell.end) cell.begin = cell.end = Home(cell);
    cell.begin = std::min(cell.begin, from);
    cell.end = std::max(cell.end, to);
    edited_.text = BuildCell(editor_.LineText(line), cell, line == t.first, reveal_);
}

const Overlay::CellText& Overlay::CellOf(const DrawnRow& row, size_t column) const {
    const bool edited = edited_.table == row.table && edited_.line == row.line && edited_.column == static_cast<int>(column);
    return edited ? edited_.text : row.table->rows[static_cast<size_t>(row.line - row.table->first)][column];
}

Overlay::Placement Overlay::Place(const DrawnRow& row, size_t c, const CellText& cell) const {
    const int left = row.bars[c] + pad_, room = row.bars[c + 1] - pad_ - left - cell.width;
    const auto height = static_cast<float>(row.bottom - row.top);
    const bool wrap = room < 0;  // the columns were narrowed because of word wrap
    if (!cell.layout) {
        const auto align = row.table->aligns[c];
        return {static_cast<float>(left + (align == markdown::table::Align::Left ? 0 : align == markdown::table::Align::Right ? room : room / 2)),
                static_cast<float>(row.top) + std::floor((height - static_cast<float>(lineHeight_)) / 2), 1};
    }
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
    const int indent = wrap || align == markdown::table::Align::Left ? 0 : align == markdown::table::Align::Right ? room : room / 2;
    out.x = static_cast<float>(left + indent);
    out.y = static_cast<float>(row.top + static_cast<int>(std::max(0.f, height - used) / 2));
    return out;
}

void Overlay::LayoutRow(Sci_Position line) {
    const Table* t = Find(line);
    if (!t || !editor_(SCI_GETLINEVISIBLE, line)) return;
    FindEdited(*t);
    const bool edited = edited_.table == t && edited_.line == line;
    if (!edited && IsSource(line)) return;
    DrawnRow row = MakeRow(*t, line);
    if (edited && edited_.column >= 0) {
        const auto c = static_cast<size_t>(edited_.column);
        LayoutCaret(edited_.text, Place(row, c, edited_.text), static_cast<size_t>(editor_(SCI_GETCURRENTPOS) - editor_(SCI_POSITIONFROMLINE, line)));
    } else if (const auto at = static_cast<size_t>(editor_(SCI_GETCURRENTPOS) - editor_(SCI_POSITIONFROMLINE, line));
               edited && at >= markdown::table::TableBegin(editor_.LineText(line), State(line))) {  // before that, the editor shows it at the mark of a quote or list
        const int gap = 2 * stroke_;
        caret_ = DrawnCaret{static_cast<float>(edited_.column == kBefore ? std::max(clipLeft_, row.left - gap) : row.bars.back() + stroke_ + gap),
                            static_cast<float>(row.top), 0, static_cast<float>(lineHeight_)};
    }
    drawn_.push_back(std::move(row));
}

Overlay::DrawnRow Overlay::MakeRow(const Table& table, Sci_Position line) const {
    const Table* t = &table;
    DrawnRow row;
    row.line = line;
    row.table = t;
    row.top = static_cast<int>(editor_(SCI_POINTYFROMPOSITION, 0, editor_(SCI_POSITIONFROMLINE, line)));
    row.bottom = row.top + lineHeight_ * static_cast<int>(editor_(SCI_WRAPCOUNT, line));
    const auto x0 = [&](Sci_Position l, size_t p) {
        return static_cast<int>(editor_(SCI_POINTXFROMPOSITION, 0, editor_(SCI_POSITIONFROMLINE, l) + static_cast<sptr_t>(p)));
    };
    row.left = x0(t->first, t->begin);
    row.cover = std::min(row.left, x0(line, markdown::table::TableBegin(editor_.LineText(line), State(line))));
    // A row shown as source has no lines above or below it. The delimiter's line is inside its own row, so always draw it.
    const bool delimiter = line == t->first + 1;
    row.topBorder = line == t->first || delimiter || (line > t->first + 2 && (edited_.line == line - 1 || !IsSource(line - 1)));
    row.bottomBorder = line == t->last && !delimiter;
    int x = row.left;
    row.bars.push_back(x);
    for (const int w : FitWidths(*t, size_.cx - row.left - stroke_)) row.bars.push_back(x += w);
    return row;
}

void Overlay::DrawRow(const DrawnRow& row) {
    const Table& t = *row.table;
    const auto bg = static_cast<COLORREF>(editor_(SCI_STYLEGETBACK, STYLE_DEFAULT));
    const bool edited = edited_.table == row.table && edited_.line == row.line;
    const auto fg = static_cast<COLORREF>(editor_(SCI_STYLEGETFORE, STYLE_DEFAULT));
    const bool header = row.line == t.first, delimiter = row.line == t.first + 1;
    const auto fill = [&](int l, int top, int r, int b, COLORREF color) {
        Fill(static_cast<float>(l), static_cast<float>(top), static_cast<float>(r), static_cast<float>(b), color);
    };
    const int right = row.bars.back() + stroke_;
    fill(clipLeft_, row.top, size_.cx, row.bottom, edited ? LineBack() : bg);
    if (header) fill(row.left, row.top, right, row.bottom, settings::theme::Mix(bg, fg, 7));

    const Row& cells = t.rows[static_cast<size_t>(row.line - t.first)];
    for (size_t c = 0; c < cells.size(); ++c) {
        const CellText& cell = CellOf(row, c);
        if (!cell.layout) continue;
        DrawContent(cell, Place(row, c, cell),
                    D2D1::RectF(static_cast<float>(row.bars[c] + stroke_), static_cast<float>(row.top),
                                static_cast<float>(row.bars[c + 1]), static_cast<float>(row.bottom)), bg,
                    edited && edited_.column == static_cast<int>(c) ? editor_(SCI_POSITIONFROMLINE, static_cast<uptr_t>(row.line)) : -1);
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
bool Overlay::HitTable(POINT pt, Sci_Position& pos, Sci_Position& on) {
    on = -1;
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
            r.line + 1 < editor_(SCI_GETLINECOUNT)) {
            pos = editor_(SCI_POSITIONFROMLINE, r.line + 1);
            return true;
        }
    }
    for (const DrawnRow& r : drawn_) {
        if (pt.y < r.top || pt.y >= r.bottom) continue;
        if (pt.x < r.cover) return false;  // on the mark of a quote or list
        const Sci_Position start = editor_(SCI_POSITIONFROMLINE, r.line);
        pos = editor_(SCI_POSITIONFROMPOINT, pt.x, pt.y);
        const Row& cells = r.table->rows[static_cast<size_t>(r.line - r.table->first)];
        if (cells.empty()) return true;  // delimiter row
        size_t c = 0;
        while (c + 1 < r.bars.size() && pt.x >= r.bars[c + 1]) ++c;
        if (c >= cells.size()) {
            pos = editor_(SCI_GETLINEENDPOSITION, r.line);
            return true;
        }
        const CellText& cell = CellOf(r, c);
        if (!cell.layout) {
            pos = start + static_cast<Sci_Position>(Home(cells[c].source));
            return true;
        }
        pos = start + PositionAt(cell, Place(r, c, cell), pt, on);
        if (on >= 0) on += start;
        return true;
    }
    return false;
}

// The '|' between cells are not visible, so the arrow keys move from cell to cell, and nothing deletes one unseen.
bool Overlay::OnTableKey(WPARAM key) {
    if ((key != VK_LEFT && key != VK_RIGHT && key != VK_UP && key != VK_DOWN && key != VK_BACK && key != VK_DELETE) || editor_(SCI_AUTOCACTIVE) ||
        editor_(SCI_GETSELECTIONS) != 1 || !editor_(SCI_GETSELECTIONEMPTY) || !Prepare())
        return false;
    const Sci_Position caret = editor_(SCI_GETCURRENTPOS), line = editor_(SCI_LINEFROMPOSITION, static_cast<uptr_t>(caret));
    const Sci_Position start = editor_(SCI_POSITIONFROMLINE, static_cast<uptr_t>(line));
    const Table* t = Find(line);
    if (!t) return false;
    const auto at = static_cast<size_t>(caret - start);
    if (line == t->first + 1) {  // up and down stay in the column
        const Sci_Position target = line + (key == VK_UP ? -1 : 1);
        if ((key != VK_UP && key != VK_DOWN) || target > t->last || !editor_(SCI_GETLINEVISIBLE, static_cast<uptr_t>(target))) return false;
        const std::string delimiter = editor_.LineText(line);
        const size_t begin = markdown::table::TableBegin(delimiter, State(line));
        const auto marks = markdown::table::Split(std::string_view(delimiter).substr(begin));
        const auto mark = std::find_if(marks.begin(), marks.end(), [&](const markdown::table::Cell& cell) { return at <= begin + cell.rawEnd; });
        const Row& cells = t->rows[static_cast<size_t>(target - t->first)];
        const auto c = static_cast<size_t>(mark - marks.begin());
        if (c >= cells.size()) return false;
        editor_(SCI_GOTOPOS, static_cast<uptr_t>(editor_(SCI_POSITIONFROMLINE, static_cast<uptr_t>(target)) + static_cast<Sci_Position>(Home(cells[c].source))));
        editor_(SCI_CHOOSECARETX);
        return true;
    }
    const int column = CellAt(*t, line, at, at);
    const Row& cells = t->rows[static_cast<size_t>(line - t->first)];
    if (column == kElsewhere || cells.empty()) return false;
    const std::string text = editor_.LineText(line);
    const auto blank = [&](size_t from, size_t to) { return text.find_first_not_of(" \t", from) >= to; };
    const auto goTo = [&](Sci_Position pos) {
        editor_(SCI_GOTOPOS, static_cast<uptr_t>(pos));
        editor_(SCI_CHOOSECARETX);
        return true;
    };
    if (key == VK_UP || key == VK_DOWN) {
        const Sci_Position target = line + (key == VK_UP ? -1 : 1);
        if (column < 0 || target < t->first || target > t->last || !editor_(SCI_GETLINEVISIBLE, static_cast<uptr_t>(target))) return false;
        const Sci_Position there = editor_(SCI_POSITIONFROMLINE, static_cast<uptr_t>(target));
        const auto c = static_cast<size_t>(column);
        if (target == t->first + 1) {  // the delimiter row is shown as source
            const std::string delimiter = editor_.LineText(target);
            const size_t begin = markdown::table::TableBegin(delimiter, State(target));
            const auto marks = markdown::table::Split(std::string_view(delimiter).substr(begin));
            return c < marks.size() && goTo(there + static_cast<Sci_Position>(begin + marks[c].begin));
        }
        const Row& others = t->rows[static_cast<size_t>(target - t->first)];
        if (c >= others.size()) return goTo(editor_(SCI_GETLINEENDPOSITION, static_cast<uptr_t>(target)));
        const CellText& other = others[c];
        if (!other.layout) return goTo(there + static_cast<Sci_Position>(Home(other.source)));
        // Several keys can come before the next paint, so find out again where the caret is.
        edited_ = {};
        FindEdited(*t);
        LayoutCaret(edited_.text, Place(MakeRow(*t, line), c, edited_.text), at);
        const DrawnRow row = MakeRow(*t, target);
        Sci_Position on = -1;
        return goTo(there + PositionAt(other, Place(row, c, other), {static_cast<LONG>(caret_->left), (row.top + row.bottom) / 2}, on));
    }
    if (column < 0) {
        if (key == VK_LEFT && column == kAfter) return goTo(start + static_cast<Sci_Position>(End(cells.back().source)));
        if (key == VK_RIGHT && column == kBefore && at >= markdown::table::TableBegin(text, State(line))) return goTo(start + static_cast<Sci_Position>(Home(cells[0].source)));
        return false;
    }
    const auto c = static_cast<size_t>(column);
    const markdown::table::Cell& cell = cells[c].source;
    if ((key == VK_LEFT || key == VK_BACK) && blank(cell.rawBegin, at)) {
        if (cell.rawBegin == 0 || (cell.rawBegin <= markdown::table::TableBegin(text, State(line)))) return false;  // no '|' before it
        if (key == VK_BACK) return true;
        return goTo(start + static_cast<Sci_Position>(c ? End(cells[c - 1].source) : cell.rawBegin - 1));
    }
    if ((key == VK_RIGHT || key == VK_DELETE) && blank(at, cell.rawEnd)) {
        const Sci_Position end = editor_(SCI_GETLINEENDPOSITION, static_cast<uptr_t>(line));
        if (start + static_cast<Sci_Position>(cell.rawEnd) >= end) return false;  // no '|' after it
        if (key == VK_DELETE) return true;
        return goTo(c + 1 < cells.size() ? start + static_cast<Sci_Position>(Home(cells[c + 1].source)) : end);
    }
    return false;
}

// Backspace at the very start of the line below a table deletes the '|' that closes the last row instead of joining the lines.
bool Overlay::OnBackspace() {
    if (!editor_(SCI_GETSELECTIONEMPTY) || editor_(SCI_GETSELECTIONS) != 1 || editor_(SCI_GETREADONLY) || editor_(SCI_AUTOCACTIVE))
        return false;
    const Sci_Position pos = editor_(SCI_GETCURRENTPOS), line = editor_(SCI_LINEFROMPOSITION, pos);
    if (line == 0 || pos != editor_(SCI_POSITIONFROMLINE, line)) return false;
    const Table* t = Find(line - 1);
    if (!t || t->last != line - 1 || t->last == t->first + 1) return false;
    const size_t bar = markdown::table::ClosingBar(editor_.LineText(line - 1));
    if (bar == std::string_view::npos) return false;
    const Sci_Position at = editor_(SCI_POSITIONFROMLINE, line - 1) + static_cast<Sci_Position>(bar);
    editor_(SCI_DELETERANGE, at, 1);
    editor_(SCI_GOTOPOS, at);
    return true;
}

}  // namespace overlay
