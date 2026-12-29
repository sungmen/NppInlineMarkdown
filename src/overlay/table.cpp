// SPDX-License-Identifier: GPL-3.0-or-later
#include "overlay/table.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <numeric>
#include <string_view>
#include <utility>

#include "markdown/markdown.h"
#include "markdown/text.h"
#include "overlay/selection.h"
#include "settings/theme.h"

namespace overlay::table {
namespace {

constexpr Sci_Position kMaxRows = 2000;  // longer tables are not rendered

}  // namespace

text::Content Tables::BuildCell(const std::string& line, const markdown::table::Cell& cell, bool header) const {
    std::string styles;
    markdown::text::StyleInline(std::string_view(line).substr(cell.begin, cell.end - cell.begin), styles, *canvas_.references);
    return text::Build(canvas_, line, cell, styles, header, true);
}

const Tables::Table* Tables::Find(Sci_Position line) {
    if (!markdown::IsTable(canvas_.State(line))) return nullptr;
    auto it = tables_.upper_bound(line);
    if (it != tables_.begin() && line <= std::prev(it)->second.last) return &std::prev(it)->second;

    Table t;
    t.first = line;
    while (!(canvas_.State(t.first) & markdown::TableHeader)) {
        if (t.first == 0 || line - t.first > kMaxRows || !markdown::IsTable(canvas_.State(t.first - 1))) return nullptr;
        --t.first;
    }
    const auto goesOn = [&](Sci_Position l) {
        const int state = canvas_.State(l);
        return markdown::IsTable(state) && !(state & markdown::TableHeader);
    };
    const Sci_Position count = canvas_(SCI_GETLINECOUNT);
    for (t.last = t.first; t.last + 1 < count && goesOn(t.last + 1); ++t.last)
        if (t.last - t.first > kMaxRows) return nullptr;
    if (t.last == t.first) return nullptr;
    const std::string delimiter = canvas_.LineText(t.first + 1);
    if (!markdown::table::ParseDelimiter(std::string_view(delimiter).substr(markdown::table::TableBegin(delimiter, canvas_.State(t.first + 1))), t.aligns)) return nullptr;
    t.begin = markdown::table::TableBegin(canvas_.LineText(t.first), canvas_.State(t.first));
    Measure(t);
    return &(tables_[t.first] = std::move(t));
}

std::vector<markdown::table::Cell> Tables::CellsIn(const std::string& text, Sci_Position line) const {
    const size_t begin = markdown::table::TableBegin(text, canvas_.State(line));
    auto cells = markdown::table::Split(std::string_view(text).substr(begin));
    for (auto& cell : cells)
        for (size_t* p : {&cell.rawBegin, &cell.rawEnd, &cell.begin, &cell.end}) *p += begin;
    return cells;
}

void Tables::Measure(Table& t) const {
    // As in GFM, the header decides the number of columns: missing cells are empty and extra cells are not shown.
    const size_t columns = t.aligns.size();
    for (Sci_Position l = t.first; l <= t.last; ++l) {
        Row row;
        if (l != t.first + 1) {
            const std::string text = canvas_.LineText(l);
            for (const markdown::table::Cell& cell : CellsIn(text, l)) {
                if (row.size() == columns) break;
                row.push_back(BuildCell(text, cell, l == t.first));
            }
        }
        t.rows.push_back(std::move(row));
    }
    t.widths.assign(columns, canvas_.pad * 4);
    for (const Row& row : t.rows)
        for (size_t c = 0; c < row.size(); ++c) t.widths[c] = std::max(t.widths[c], row[c].width + canvas_.pad * 2);
}

// With word wrap there is no horizontal scrolling, so fit the table to the window.
// Columns narrower than an equal share stay as they are; the others share the remaining width in proportion to their content.
std::vector<int> Tables::FitWidths(const Table& t, int available) const {
    std::vector<int> widths = t.widths;
    if (edited_.table == &t && edited_.column >= 0) {
        int& width = widths[static_cast<size_t>(edited_.column)];
        width = std::max(width, edited_.text.width + canvas_.pad * 2 + canvas_.stroke);  // with room for the caret
    }
    if (canvas_(SCI_GETWRAPMODE) == SC_WRAP_NONE || std::accumulate(widths.begin(), widths.end(), 0) <= available)
        return widths;
    const int fair = available / static_cast<int>(widths.size());
    int room = available, total = 0;
    for (const int w : widths) (w <= fair ? room : total) += w <= fair ? -w : w;
    for (int& w : widths)
        if (w > fair) w = std::max(canvas_.pad * 4, MulDiv(w, room, total));
    return widths;
}

int Tables::CellAt(const Table& t, Sci_Position line, size_t from, size_t to) const {
    const Row& cells = t.rows[static_cast<size_t>(line - t.first)];
    for (size_t c = 0; c < cells.size(); ++c)
        if (from >= cells[c].source.rawBegin && to <= cells[c].source.rawEnd) return static_cast<int>(c);
    if (from != to || cells.empty()) return kElsewhere;
    if (to < cells[0].source.rawBegin) return kBefore;
    const std::string text = canvas_.LineText(line);
    return from > cells.back().source.rawEnd && text.find_first_not_of(" \t\r\n", cells.back().source.rawEnd + 1) == std::string::npos ? kAfter : kElsewhere;
}

// Where the caret goes in an empty cell, or else where the content of the cell starts
static size_t Home(const markdown::table::Cell& cell) {
    return cell.begin < cell.end ? cell.begin : std::min(cell.rawBegin + 1, cell.rawEnd);
}
static size_t End(const markdown::table::Cell& cell) { return cell.begin < cell.end ? cell.end : Home(cell); }

void Tables::FindEdited(const Table& t) {
    if (canvas_.reveal || edited_.table == &t) return;
    size_t from = 0, to = 0;
    const Sci_Position line = canvas_(SCI_LINEFROMPOSITION, static_cast<uptr_t>(canvas_(SCI_GETCURRENTPOS)));
    if (line < t.first || line > t.last || line == t.first + 1 || !selection::IsInside(canvas_, line, from, to)) return;
    const int column = CellAt(t, line, from, to);
    if (column == kElsewhere) return;
    edited_ = {&t, line, column, {}};
    if (column < 0) return;
    markdown::table::Cell cell = t.rows[static_cast<size_t>(line - t.first)][static_cast<size_t>(column)].source;
    // Spaces around the content count as far as the caret is in them.
    if (cell.begin >= cell.end) cell.begin = cell.end = Home(cell);
    cell.begin = std::min(cell.begin, from);
    cell.end = std::max(cell.end, to);
    edited_.text = BuildCell(canvas_.LineText(line), cell, line == t.first);
}

bool Tables::IsSource(const Table& t, Sci_Position line) const {
    const bool top = line <= t.first + 1;
    if (IsEdited(&t, top ? t.first : line)) return false;
    return top ? selection::Touches(canvas_, t.first, t.first + 1) : selection::Touches(canvas_, line, line);
}

const text::Content& Tables::CellOf(const Drawn& row, size_t column) const {
    const bool edited = IsEdited(row.table, row.line) && edited_.column == static_cast<int>(column);
    return edited ? edited_.text : row.table->rows[static_cast<size_t>(row.line - row.table->first)][column];
}

text::Placement Tables::Place(const Drawn& row, size_t c, const text::Content& cell) const {
    const int left = row.bars[c] + canvas_.pad, room = row.bars[c + 1] - canvas_.pad - left - cell.width;
    const auto height = static_cast<float>(row.bottom - row.top);
    const bool wrap = room < 0;  // the columns were narrowed because of word wrap
    const auto top = static_cast<float>(row.top + row.shift);
    if (!cell.layout) {
        const auto align = row.table->aligns[c];
        return {static_cast<float>(left + (align == markdown::table::Align::Left ? 0 : align == markdown::table::Align::Right ? room : room / 2)),
                top + std::floor((height - static_cast<float>(canvas_.lineHeight)) / 2), 1};
    }
    cell.layout->SetWordWrapping(wrap ? DWRITE_WORD_WRAPPING_CHARACTER : DWRITE_WORD_WRAPPING_NO_WRAP);
    text::Placement out;
    float used = 0;
    for (;; out.scale -= 0.05f) {
        cell.layout->SetMaxWidth(wrap ? std::max(1, room + cell.width) / out.scale : 1e5f);
        DWRITE_TEXT_METRICS metrics{};
        cell.layout->GetMetrics(&metrics);
        used = static_cast<float>(canvas_.lineHeight) * static_cast<float>(metrics.lineCount) * out.scale;
        if (!wrap || used <= height || out.scale < 0.5f) break;
    }
    const auto align = row.table->aligns[c];
    const int indent = wrap || align == markdown::table::Align::Left ? 0 : align == markdown::table::Align::Right ? room : room / 2;
    out.x = static_cast<float>(left + indent);
    out.y = top + std::floor(std::max(0.f, height - used) / 2);
    return out;
}

// The text is at the height of the default font, and characters from other fonts can be taller than that.
void Tables::KeepClearOfLines(Drawn& row) const {
    row.shift = (row.end - row.bottom) / 2;
    float top = static_cast<float>(row.end), bottom = static_cast<float>(row.top - canvas_.lineHeight);
    for (size_t c = 0; c + 1 < row.bars.size() && c < row.table->rows[static_cast<size_t>(row.line - row.table->first)].size(); ++c) {
        const text::Content& cell = CellOf(row, c);
        if (!cell.layout) continue;
        const text::Placement at = Place(row, c, cell);
        const text::Ink ink = text::MeasureInk(cell.layout.Get());
        if (ink.bottom <= ink.top) continue;
        top = std::min(top, at.y + ink.top * at.scale);
        bottom = std::max(bottom, at.y + std::max(ink.bottom, text::UnderlineBottom(cell.layout.Get())) * at.scale);
    }
    if (bottom <= top) return;
    // One stroke of space to the lines. The top line is inside the row, and the bottom line only in the header and the last row.
    const int inside = row.bottomBorder || row.end != row.bottom ? canvas_.stroke : 0;
    const float up = static_cast<float>(row.top + 2 * canvas_.stroke) - top;
    const float down = static_cast<float>(row.end - inside - canvas_.stroke) - bottom;
    const bool center = row.end != row.bottom || up > down;
    const auto shift = static_cast<int>(std::lround(center ? (up + down) / 2 : std::clamp(0.f, std::ceil(up), std::max(std::ceil(up), std::floor(down)))));
    // In a small font not everything may fit. Then never push an underline out of the row.
    const int most = std::max(0, static_cast<int>(static_cast<float>(row.end - inside) - std::ceil(bottom)));
    row.shift += std::min(shift, most);
}

void Tables::Layout(Sci_Position line) {
    const Table* t = Find(line);
    if (!t || !canvas_(SCI_GETLINEVISIBLE, line)) return;
    FindEdited(*t);
    const bool edited = IsEdited(t, line);
    if (IsSource(*t, line)) return;
    Drawn row = MakeRow(*t, line);
    if (edited && edited_.column >= 0) {
        const auto c = static_cast<size_t>(edited_.column);
        caret_.Place(edited_.text, Place(row, c, edited_.text), static_cast<size_t>(canvas_(SCI_GETCURRENTPOS) - canvas_(SCI_POSITIONFROMLINE, line)));
    } else if (const auto at = static_cast<size_t>(canvas_(SCI_GETCURRENTPOS) - canvas_(SCI_POSITIONFROMLINE, line));
               edited && at >= markdown::table::TableBegin(canvas_.LineText(line), canvas_.State(line))) {  // before that, the editor shows it at the mark of a quote or list
        caret_.Place(edited_.column == kBefore ? std::max(canvas_.clipLeft, row.left - Gap()) : row.bars.back() + canvas_.stroke + Gap(), row.top + row.shift);
    }
    drawn_.push_back(std::move(row));
}

Tables::Drawn Tables::MakeRow(const Table& table, Sci_Position line) const {
    Drawn row;
    row.line = line;
    row.table = &table;
    row.top = static_cast<int>(canvas_(SCI_POINTYFROMPOSITION, 0, canvas_(SCI_POSITIONFROMLINE, line)));
    row.bottom = row.top + canvas_.lineHeight * static_cast<int>(canvas_(SCI_WRAPCOUNT, line));
    const auto x0 = [&](Sci_Position l, size_t p) {
        return static_cast<int>(canvas_(SCI_POINTXFROMPOSITION, 0, canvas_(SCI_POSITIONFROMLINE, l) + static_cast<sptr_t>(p)));
    };
    row.left = x0(table.first, table.begin);
    row.cover = std::min(row.left, x0(line, markdown::table::TableBegin(canvas_.LineText(line), canvas_.State(line))));
    // A row shown as source has no lines above or below it, except that the header keeps the line below it.
    const bool delimiter = line == table.first + 1;
    row.topBorder = line == table.first || (!delimiter && !IsSource(table, line - 1));
    row.bottomBorder = line == table.last || delimiter;
    row.end = row.bottom;
    if (line == table.first && canvas_(SCI_GETLINEVISIBLE, line + 1)) row.end += canvas_.lineHeight * static_cast<int>(canvas_(SCI_WRAPCOUNT, line + 1));
    int x = row.left;
    row.bars.push_back(x);
    for (const int w : FitWidths(table, canvas_.size.cx - row.left - canvas_.stroke)) row.bars.push_back(x += w);
    KeepClearOfLines(row);
    return row;
}

void Tables::Draw() {
    // From below, because the text of the header goes on into the delimiter row.
    for (auto row = drawn_.rbegin(); row != drawn_.rend(); ++row) Draw(*row);
}

void Tables::Draw(const Drawn& row) {
    canvas_.Cover(row.top, row.top + canvas_.lineHeight, row.cover);
    canvas_.Cover(row.top + canvas_.lineHeight, row.bottom, canvas_.clipLeft);  // lines wrapped by the editor start at the left edge
    const Table& t = *row.table;
    const auto bg = static_cast<COLORREF>(canvas_(SCI_STYLEGETBACK, STYLE_DEFAULT));
    const bool edited = IsEdited(row.table, row.line);
    // The caret before a row in a quote or list is where the editor is visible.
    if (edited && edited_.column == kBefore) canvas_.CoverBox({row.left - Gap(), row.top, row.left, row.top + canvas_.lineHeight});
    const auto fg = static_cast<COLORREF>(canvas_(SCI_STYLEGETFORE, STYLE_DEFAULT));
    const bool header = row.line == t.first, delimiter = row.line == t.first + 1;
    const auto fill = [&](int l, int top, int r, int b, COLORREF color) {
        canvas_.Fill(static_cast<float>(l), static_cast<float>(top), static_cast<float>(r), static_cast<float>(b), color);
    };
    const int right = row.bars.back() + canvas_.stroke;
    fill(canvas_.clipLeft, row.top, canvas_.size.cx, row.bottom, edited ? selection::LineBack(canvas_) : bg);
    if (header || delimiter) fill(row.left, row.top, right, row.bottom, settings::theme::Mix(bg, fg, 7));

    const Row& cells = t.rows[static_cast<size_t>(row.line - t.first)];
    for (size_t c = 0; c < cells.size(); ++c) {
        const text::Content& cell = CellOf(row, c);
        if (!cell.layout) continue;
        text::Draw(canvas_, cell, Place(row, c, cell),
                   D2D1::RectF(static_cast<float>(row.bars[c] + canvas_.stroke), static_cast<float>(row.top),
                               static_cast<float>(row.bars[c + 1]), static_cast<float>(row.end)), bg,
                   edited && edited_.column == static_cast<int>(c) ? canvas_(SCI_POSITIONFROMLINE, static_cast<uptr_t>(row.line)) : -1);
    }

    for (const int x : row.bars) fill(x, row.top, x + canvas_.stroke, row.bottom, lineColor_);
    // The line below the header is in the delimiter row.
    if (row.topBorder && row.line != t.first + 2) fill(row.left, row.top, right, row.top + canvas_.stroke, lineColor_);
    if (row.bottomBorder) fill(row.left, row.bottom - canvas_.stroke, right, row.bottom, lineColor_);
}

bool Tables::HitTest(POINT pt, Sci_Position& pos, Sci_Position& on) const {
    on = -1;
    const int slack = 3 * canvas_.stroke;
    const auto inside = [&](const Drawn& r) { return pt.x >= r.left && pt.x <= r.bars.back() + canvas_.stroke; };
    for (const Drawn& r : drawn_) {
        if (!inside(r)) continue;
        // A top line leads to the row below it, and the bottom line to the line right after the table.
        if (r.topBorder && pt.y >= r.top - slack && pt.y < r.top) {
            pt.y = r.top;
            break;
        }
        if (r.bottomBorder && r.line == r.table->last && pt.y >= r.bottom - slack - canvas_.stroke && pt.y < r.bottom + slack &&
            r.line + 1 < canvas_(SCI_GETLINECOUNT)) {
            pos = canvas_(SCI_POSITIONFROMLINE, r.line + 1);
            return true;
        }
    }
    for (const Drawn& r : drawn_) {
        if (pt.y < r.top || pt.y >= r.end) continue;
        if (pt.x < r.cover) return false;  // on the mark of a quote or list
        const Sci_Position start = canvas_(SCI_POSITIONFROMLINE, r.line);
        pos = canvas_(SCI_POSITIONFROMPOINT, pt.x, pt.y);
        const Row& cells = r.table->rows[static_cast<size_t>(r.line - r.table->first)];
        if (cells.empty()) return true;  // delimiter row
        size_t c = 0;
        while (c + 1 < r.bars.size() && pt.x >= r.bars[c + 1]) ++c;
        if (c >= cells.size()) {
            pos = canvas_(SCI_GETLINEENDPOSITION, r.line);
            return true;
        }
        const text::Content& cell = CellOf(r, c);
        if (!cell.layout) {
            pos = start + static_cast<Sci_Position>(Home(cells[c].source));
            return true;
        }
        pos = start + text::PositionAt(cell, Place(r, c, cell), pt, on);
        if (on >= 0) on += start;
        return true;
    }
    return false;
}

bool Tables::Wants(WPARAM key) const {
    return (key == VK_UP || key == VK_DOWN || key == VK_LEFT || key == VK_RIGHT || key == VK_BACK || key == VK_DELETE) && !canvas_(SCI_AUTOCACTIVE) &&
           canvas_(SCI_GETSELECTIONS) == 1 && canvas_(SCI_GETSELECTIONEMPTY);
}

// Where the '|' are not visible, the arrow keys move from cell to cell, and nothing deletes one unseen.
bool Tables::OnKey(WPARAM key) {
    const Sci_Position caret = canvas_(SCI_GETCURRENTPOS), line = canvas_(SCI_LINEFROMPOSITION, static_cast<uptr_t>(caret));
    const Table* t = Find(line);
    if (!t) return false;
    const auto at = static_cast<size_t>(caret - canvas_(SCI_POSITIONFROMLINE, static_cast<uptr_t>(line)));
    if (key == VK_UP || key == VK_DOWN) return MoveToRow(*t, line, line + (key == VK_UP ? -1 : 1), at);
    return !canvas_.reveal && line != t->first + 1 && MoveToCell(*t, line, at, key);
}

bool Tables::GoTo(Sci_Position pos) const {
    canvas_(SCI_GOTOPOS, static_cast<uptr_t>(pos));
    canvas_(SCI_CHOOSECARETX);
    return true;
}

bool Tables::MoveToRow(const Table& t, Sci_Position line, Sci_Position target, size_t at) {
    if (target < t.first || target > t.last || !canvas_(SCI_GETLINEVISIBLE, static_cast<uptr_t>(target))) return false;
    const Sci_Position there = canvas_(SCI_POSITIONFROMLINE, static_cast<uptr_t>(target)), delimiter = t.first + 1;
    const Row& others = t.rows[static_cast<size_t>(target - t.first)];
    if (line == delimiter) {  // it is shown as source
        const auto marks = CellsIn(canvas_.LineText(line), line);
        const auto mark = std::find_if(marks.begin(), marks.end(), [&](const markdown::table::Cell& cell) { return at <= cell.rawEnd; });
        const auto c = static_cast<size_t>(mark - marks.begin());
        return c < others.size() && GoTo(there + static_cast<Sci_Position>(Home(others[c].source)));
    }
    const int column = CellAt(t, line, at, at);
    if (column < 0) return false;
    const auto c = static_cast<size_t>(column);
    if (target == delimiter) {
        const auto marks = CellsIn(canvas_.LineText(target), target);
        return c < marks.size() && GoTo(there + static_cast<Sci_Position>(marks[c].begin));
    }
    if (c >= others.size()) return GoTo(canvas_(SCI_GETLINEENDPOSITION, static_cast<uptr_t>(target)));
    const text::Content& other = others[c];
    if (!other.layout) return GoTo(there + static_cast<Sci_Position>(Home(other.source)));
    // From where the character is in the rendered cell, because it is in another place in the source.
    const text::Content& cell = t.rows[static_cast<size_t>(line - t.first)][c];
    caret_.Place(cell, Place(MakeRow(t, line), c, cell), at);
    const Drawn row = MakeRow(t, target);
    Sci_Position on = -1;
    return GoTo(there + text::PositionAt(other, Place(row, c, other), {static_cast<LONG>(caret_.Left()), (row.top + row.bottom) / 2}, on));
}

bool Tables::MoveToCell(const Table& t, Sci_Position line, size_t at, WPARAM key) const {
    const int column = CellAt(t, line, at, at);
    const Row& cells = t.rows[static_cast<size_t>(line - t.first)];
    if (column == kElsewhere || cells.empty()) return false;
    const Sci_Position start = canvas_(SCI_POSITIONFROMLINE, static_cast<uptr_t>(line));
    const std::string text = canvas_.LineText(line);
    const size_t begin = markdown::table::TableBegin(text, canvas_.State(line));
    if (column < 0) {
        if (key == VK_LEFT && column == kAfter) return GoTo(start + static_cast<Sci_Position>(End(cells.back().source)));
        if (key == VK_RIGHT && column == kBefore && at >= begin) return GoTo(start + static_cast<Sci_Position>(Home(cells[0].source)));
        return false;
    }
    const auto blank = [&](size_t from, size_t to) { return text.find_first_not_of(" \t", from) >= to; };
    const auto c = static_cast<size_t>(column);
    const markdown::table::Cell& cell = cells[c].source;
    if ((key == VK_LEFT || key == VK_BACK) && blank(cell.rawBegin, at)) {
        if (cell.rawBegin == 0 || cell.rawBegin <= begin) return false;  // no '|' before it
        if (key == VK_BACK) return true;
        return GoTo(start + static_cast<Sci_Position>(c ? End(cells[c - 1].source) : cell.rawBegin - 1));
    }
    if ((key == VK_RIGHT || key == VK_DELETE) && blank(at, cell.rawEnd)) {
        const Sci_Position end = canvas_(SCI_GETLINEENDPOSITION, static_cast<uptr_t>(line));
        if (start + static_cast<Sci_Position>(cell.rawEnd) >= end) return false;  // no '|' after it
        if (key == VK_DELETE) return true;
        return GoTo(c + 1 < cells.size() ? start + static_cast<Sci_Position>(Home(cells[c + 1].source)) : end);
    }
    return false;
}

// Backspace at the very start of the line below a table deletes the '|' that closes the last row instead of joining the lines.
bool Tables::OnBackspace() {
    if (!canvas_(SCI_GETSELECTIONEMPTY) || canvas_(SCI_GETSELECTIONS) != 1 || canvas_(SCI_GETREADONLY) || canvas_(SCI_AUTOCACTIVE))
        return false;
    const Sci_Position pos = canvas_(SCI_GETCURRENTPOS), line = canvas_(SCI_LINEFROMPOSITION, pos);
    if (line == 0 || pos != canvas_(SCI_POSITIONFROMLINE, line)) return false;
    const Table* t = Find(line - 1);
    if (!t || t->last != line - 1 || t->last == t->first + 1) return false;
    const size_t bar = markdown::table::ClosingBar(canvas_.LineText(line - 1));
    if (bar == std::string_view::npos) return false;
    const Sci_Position at = canvas_(SCI_POSITIONFROMLINE, line - 1) + static_cast<Sci_Position>(bar);
    canvas_(SCI_DELETERANGE, at, 1);
    canvas_(SCI_GOTOPOS, at);
    return true;
}

}  // namespace overlay::table
