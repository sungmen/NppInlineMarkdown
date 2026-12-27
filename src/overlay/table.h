// SPDX-License-Identifier: GPL-3.0-or-later
// Tables, drawn as a grid with fitted column widths, and the keys that move the caret in them
#pragma once
#include <windows.h>

#include <map>
#include <string>
#include <vector>

#include "markdown/table.h"
#include "overlay/canvas.h"
#include "overlay/caret.h"
#include "overlay/text.h"

namespace overlay::table {

class Tables {
public:
    Tables(canvas::Canvas& canvas, caret::Caret& caret) : canvas_(canvas), caret_(caret) {}

    void SetLineColor(COLORREF color) { lineColor_ = color; }

    // Forgets the tables too, because the document or its look has changed.
    void Reset() {
        Clear();
        tables_.clear();
    }
    void Clear() {
        drawn_.clear();
        edited_ = {};
    }
    bool IsEmpty() const { return drawn_.empty(); }
    // Finds out where to draw the line, if it is a row of a table.
    void Layout(Sci_Position line);
    void Draw();
    // Finds the source position if a row or a border was clicked. on: that of the character there, or -1
    bool HitTest(POINT pt, Sci_Position& pos, Sci_Position& on) const;

    // Whether a key can have a meaning of its own in a table now. Call this first, and then prepare the canvas.
    bool Wants(WPARAM key) const;
    // Returns whether the key was handled.
    bool OnKey(WPARAM key);
    // Backspace below a table. Returns whether it was handled.
    bool OnBackspace();

private:
    using Row = std::vector<text::Content>;
    struct Table {
        Sci_Position first = 0, last = 0;  // first=header, first+1=delimiter row
        size_t begin = 0;                  // position in the header line where its cells start
        std::vector<markdown::table::Align> aligns;
        std::vector<Row> rows;             // the delimiter row is an empty row
        std::vector<int> widths;           // column widths including padding
    };
    struct Drawn {
        Sci_Position line = 0;
        const Table* table = nullptr;
        int left = 0, top = 0, bottom = 0;
        int cover = 0;                     // x coordinate where the source starts. Quote and list marks before it stay visible.
        bool topBorder = false, bottomBorder = false;
        std::vector<int> bars;             // x coordinates of the vertical lines (number of columns + 1)
    };
    static constexpr int kBefore = -1, kAfter = -2, kElsewhere = -3;
    // The row with the caret. The cell with it shows its source, and the others stay rendered.
    struct Edited {
        const Table* table = nullptr;
        Sci_Position line = -1;
        int column = kBefore;              // or kAfter
        text::Content text;                // of the cell
    };

    const Table* Find(Sci_Position line);
    void Measure(Table& t) const;
    std::vector<markdown::table::Cell> CellsIn(const std::string& text, Sci_Position line) const;
    text::Content BuildCell(const std::string& line, const markdown::table::Cell& cell, bool header, bool source) const;
    std::vector<int> FitWidths(const Table& t, int available) const;
    Drawn MakeRow(const Table& t, Sci_Position line) const;
    text::Placement Place(const Drawn& row, size_t column, const text::Content& cell) const;
    int CellAt(const Table& t, Sci_Position line, size_t from, size_t to) const;
    void FindEdited(const Table& t);
    bool IsEdited(const Table* t, Sci_Position line) const { return edited_.table == t && edited_.line == line; }
    const text::Content& CellOf(const Drawn& row, size_t column) const;
    void Draw(const Drawn& row);
    bool GoTo(Sci_Position pos) const;
    bool MoveToRow(const Table& t, Sci_Position line, Sci_Position target, size_t at);
    bool MoveToCell(const Table& t, Sci_Position line, size_t at, WPARAM key) const;

    canvas::Canvas& canvas_;
    caret::Caret& caret_;
    COLORREF lineColor_ = 0;
    std::map<Sci_Position, Table> tables_;  // by first line
    std::vector<Drawn> drawn_;
    Edited edited_;
};

}  // namespace overlay::table
