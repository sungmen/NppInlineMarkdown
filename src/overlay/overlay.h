// SPDX-License-Identifier: GPL-3.0-or-later
// Draws tables, large headings, checkboxes, diagrams and images in a transparent window over the editor, except where several lines are selected.
// The document and line layout do not change, so borders have no line numbers.
#pragma once
#include <windows.h>
#include <d2d1.h>
#include <dwrite.h>
#include <wrl/client.h>

#include <array>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "editor/editor.h"
#include "markdown/markdown.h"
#include "markdown/table.h"
#include "media/picture.h"

namespace overlay {

class Overlay {
public:
    // settled is called when the mouse action is over and the line layout may change.
    // painted is called after the editor has painted.
    // linkClicked is called with the position that was double-clicked, which may be in a link.
    void Attach(const editor::Editor& editor, void (*settled)(HWND), void (*painted)(),
                void (*linkClicked)(HWND, Sci_Position));
    // While a button is down. If lines moved now, the range being selected by dragging would be wrong.
    bool IsMouseBusy() const { return mouseDown_ || settling_; }
    void SetActive(bool active, COLORREF line);
    // Call when the reference definitions of the document have changed.
    void SetReferences(std::shared_ptr<const markdown::References> references) {
        references_ = std::move(references);
        Invalidate();
    }
    // Text size (%) for each heading level. At 100, what Scintilla draws is left as it is.
    void SetHeadingScales(const std::array<int, 6>& scales) { headingScales_ = scales; }
    // Which checkboxes to draw. The others are shown as a character by Scintilla.
    void SetCheckboxes(bool unchecked, bool checked) {
        drawUnchecked_ = unchecked;
        drawChecked_ = checked;
    }
    // Whether a heading level (1 to 6) needs space below because its real text height does not fit in one line.
    bool NeedsHeadingSpace(int level);
    // Folder of the document, for the images in it
    void SetFolder(const std::wstring& folder) { folder_ = folder; }
    // Whether to load images from the web. Call before SetActive.
    void SetWebImages(bool on) { webImages_ = on; }
    // Whether the marks next to the caret are shown
    void SetReveal(bool on) { reveal_ = on; }
    // Rows of space needed below a line for the diagram, formula or image that ends there, or -1 if that is not known yet.
    // Formulas and images are below their source, not in place of it, if one of the lines from..to is theirs.
    int SpaceBelow(Sci_Position line, Sci_Position from, Sci_Position to);
    // Last line of the diagram, formula or images with this line, or the line itself
    Sci_Position BlockEnd(Sci_Position line);
    // Call when a diagram, formula or image is ready.
    void Redraw() const {
        if (active_) InvalidateRect(editor_.hwnd, nullptr, FALSE);
    }
    // Call when the document text has changed.
    void Invalidate() {
        tables_.clear();
        edited_ = {};
        drawn_.clear();
        blocks_.clear();
        clicks_.count = 0;
    }

private:
    static constexpr UINT_PTR kSettleTimer = 0x4D4B, kCaretTimer = 0x4D4C;  // values that do not clash with the numbers Scintilla uses
    void TrackMouse(UINT msg, WPARAM w);
    void (*settled_)(HWND) = nullptr;
    void (*painted_)() = nullptr;
    void (*linkClicked_)(HWND, Sci_Position) = nullptr;
    std::shared_ptr<const markdown::References> references_ = std::make_shared<markdown::References>();
    bool mouseDown_ = false, settling_ = false;

    template <class T> using ComPtr = Microsoft::WRL::ComPtr<T>;
    struct Run {
        int style = 0;
        UINT32 begin = 0, length = 0;
    };
    // src is the byte position in the source line for each character on screen.
    struct CellText {
        markdown::table::Cell source;
        std::wstring text;
        std::vector<size_t> src;
        std::vector<Run> runs;             // runs of the same style
        ComPtr<IDWriteTextLayout> layout;  // null for an empty cell
        int width = 0;
    };
    using Row = std::vector<CellText>;
    struct Table {
        Sci_Position first = 0, last = 0;  // first=header, first+1=delimiter row
        size_t begin = 0;                  // position in the header line where its cells start
        std::vector<markdown::table::Align> aligns;
        std::vector<Row> rows;             // the delimiter row is an empty row
        std::vector<int> widths;           // column widths including padding
    };
    struct DrawnRow {
        Sci_Position line = 0;
        const Table* table = nullptr;
        int left = 0, top = 0, bottom = 0;
        int cover = 0;                     // x coordinate where the source starts. Quote and list marks before it stay visible.
        bool topBorder = false, bottomBorder = false;
        std::vector<int> bars;             // x coordinates of the vertical lines (number of columns + 1)
    };

    // --- Text (overlay_text.cpp) ---
    // styles holds one style per byte, starting at cell.begin.
    CellText BuildText(const std::string& line, const markdown::table::Cell& cell, const std::string& styles, bool header,
                       bool tableCell) const;
    void SetFont(IDWriteTextLayout* layout, int style, bool header, DWRITE_TEXT_RANGE range) const;
    ComPtr<IDWriteTextLayout> MakeLayout(const std::wstring& text) const;
    // Cell text laid out to fit the column width. scale is the ratio by which it shrinks when it is taller than the row.
    struct Placement {
        float x = 0, y = 0, scale = 1;
    };

    struct DrawnHeading {
        Sci_Position line = 0;
        int top = 0, bottom = 0;
        int bandTop = 0, bandBottom = 0;   // range painted in the background color; the rest keeps the body background
        COLORREF back = 0;
        bool folded = false, edited = false;  // edited: whether it has the caret
        CellText text;
        Placement at;
    };
    // Vertical range where the text is actually painted (in layout coordinates)
    struct Ink {
        float top = 0, bottom = 0;
    };
    static Ink MeasureInk(IDWriteTextLayout* layout);
    // start: where the line starts in the document if its selected text is to be marked
    void DrawContent(const CellText& cell, const Placement& at, const D2D1_RECT_F& clip, COLORREF bg, Sci_Position start = -1);
    // on: position of the character at this point, or -1 beside the text
    Sci_Position PositionAt(const CellText& cell, const Placement& at, POINT pt, Sci_Position& on) const;

    // --- Caret and selected text (overlay_caret.cpp) ---
    struct DrawnCaret {
        float left = 0, top = 0;
        float next = 0;                    // width of the character after it, or 0
        float height = 0;
    };
    struct Range {
        Sci_Position begin = 0, end = 0;
    };
    // Whether the only caret, or all of the selected text, is in this line. from and to receive its columns.
    bool IsEdited(Sci_Position line, size_t& from, size_t& to) const;
    bool HasFocus() const;
    COLORREF LineBack() const;             // background of the line with the caret
    void LayoutCaret(const CellText& cell, const Placement& at, size_t column);
    void DrawSelected(const CellText& cell, Sci_Position start);
    bool IsComposing() const;
    void DrawCaret();
    bool UpdateCaret();
    bool ScrollToCaret();
    void PlaceInputMethod() const;

    // --- Headings (overlay_heading.cpp) ---
    // Vertical range the text of this level can take. It is the same whatever the heading says, so text heights stay even.
    Ink HeadingInk(int level) const;
    bool LayoutHeading(Sci_Position line);
    CellText BuildHeading(Sci_Position line, const markdown::Reveal& reveal, bool edited) const;
    void PlaceHeading(DrawnHeading& h, int level, int left, bool spaced) const;
    void DrawHeading(const DrawnHeading& h);
    bool HitHeading(POINT pt, Sci_Position& pos, Sci_Position& on) const;

    // --- Checkboxes (overlay_checkbox.cpp) ---
    struct DrawnCheckbox {
        Sci_Position pos = 0;
        int left = 0, top = 0, size = 0;
        bool checked = false;
        COLORREF fore = 0, back = 0;
    };
    void LayoutCheckbox(Sci_Position line);
    void DrawCheckbox(const DrawnCheckbox& box);
    Sci_Position CheckboxAt(POINT pt) const;  // position of its '[', or -1
    void ToggleCheckbox(Sci_Position pos);

    // --- Tables (overlay_table.cpp) ---
    int State(Sci_Position line) const;    // styles the line first if needed
    const Table* Find(Sci_Position line);
    void Measure(Table& t);
    std::vector<markdown::table::Cell> CellsIn(const std::string& text, Sci_Position line) const;
    CellText BuildCell(const std::string& line, const markdown::table::Cell& cell, bool header, bool source) const;
    std::vector<int> FitWidths(const Table& t, int available) const;
    Placement Place(const DrawnRow& row, size_t column, const CellText& cell) const;
    static constexpr int kBefore = -1, kAfter = -2, kElsewhere = -3;
    int CellAt(const Table& t, Sci_Position line, size_t from, size_t to) const;
    // The row with the caret. The cell with it shows its source, and the others stay rendered.
    struct Edited {
        const Table* table = nullptr;
        Sci_Position line = -1;
        int column = kBefore;              // or kAfter
        CellText text;                     // of the cell
    };
    void FindEdited(const Table& t);
    const CellText& CellOf(const DrawnRow& row, size_t column) const;
    DrawnRow MakeRow(const Table& t, Sci_Position line) const;
    void LayoutRow(Sci_Position line);
    void DrawRow(const DrawnRow& row);
    bool HitTable(POINT pt, Sci_Position& pos, Sci_Position& on);
    bool OnBackspace();
    bool OnTableKey(WPARAM key);
    bool GoTo(Sci_Position pos) const;
    bool MoveToRow(const Table& t, Sci_Position line, Sci_Position target, size_t at);
    bool MoveToCell(const Table& t, Sci_Position line, size_t at, WPARAM key) const;

    // --- Diagrams, formulas and images (overlay_picture.cpp) ---
    struct Item {
        std::wstring source;               // code of the diagram or formula, or path or web address of the image. Empty if it cannot be shown.
        std::wstring text;                 // shown if the image is missing
        Sci_Position line = 0;
        int column = 0;                    // where it starts in the line
        bool fromWeb = false, space = false, newRow = false;
    };
    // A fenced code block, a paragraph of formulas, or lines with images
    struct Block {
        enum Kind { Diagram, Math, Image };
        Sci_Position first = 0, last = 0;
        Kind kind = Diagram;
        bool code = false;                 // whether it is a fenced code block
        std::vector<int> columns;          // where the text of each line starts. For code, only that of the first.
        std::vector<Item> items;           // one diagram, or the formulas or images. Empty if there is nothing to show, as for other code.
        int asked = -1;                    // rows of space that were already asked for
    };
    // A picture, or the text of an image that is missing
    struct Placed {
        std::shared_ptr<const media::picture::Picture> picture;
        ComPtr<IDWriteTextLayout> text;
        Sci_Position pos = -1;             // of an image, which a double-click opens
        float left = 0, top = 0, width = 0, height = 0;
    };
    struct Sized {
        std::vector<Placed> placed;        // from the left and top of the block. Empty if nothing is ready or valid.
        bool known = false;
        float height = 0, room = 0;        // room: the width there is
        int rows = 0, space = 0;           // rows of the source, and rows needed below them
    };
    struct Cover {
        int top = 0, bottom = 0, left = 0;
    };
    struct DrawnPicture {
        Sci_Position first = 0, last = 0;
        int top = 0, bottom = 0;
        std::vector<Cover> covers;         // what it hides of the editor
        std::vector<Placed> placed;        // on the screen
    };
    Block* FindBlock(Sci_Position line);
    // The block with this line, if it is of that kind
    std::optional<Block> ReadCode(const markdown::Source& source, int line) const;
    std::optional<Block> ReadMath(const markdown::Source& source, int line) const;
    std::optional<Block> ReadImages(const markdown::Source& source, int line) const;
    media::picture::Look LookOf(const Block& block) const;
    void LayoutMissing(Placed& image, const std::wstring& text) const;
    bool FitSpace(Block& block, Sized& sized, bool& below, int space);
    void PlacePictures(DrawnPicture& drawn, const Block& block, const Sized& sized, Sci_Position start) const;
    void CoverSource(DrawnPicture& drawn, const Block& block, bool below) const;
    int SourceLeft(const Block& block, Sci_Position line) const;  // x coordinate where the marks of its quote or list end
    // below: whether the pictures are shown below the source instead of in its place
    Sized Measure(const Block& block, bool draw, bool below);
    // Puts the pictures side by side as in a web page, and returns their height.
    float Arrange(const Block& block, std::vector<Placed>& placed, float room) const;
    Sci_Position LayoutPicture(Sci_Position line);  // last line of the block, or -1 if the line is not in one
    void DrawPicture(const DrawnPicture& p);
    bool HitPicture(POINT pt, Sci_Position& pos, Sci_Position& on) const;

    // --- Window and common handling (overlay.cpp) ---
    void Reset();
    void ClearDrawn();
    bool IsEmpty() const { return drawn_.empty() && headings_.empty() && checkboxes_.empty() && pictures_.empty(); }
    void Update();
    bool Prepare();
    void Layout();
    void Show();
    void Fill(float left, float top, float right, float bottom, COLORREF color);
    bool IsSource(Sci_Position line) const { return IsSource(line, line); }
    bool IsSource(Sci_Position first, Sci_Position last) const;  // whether any of these lines is
    bool HitTest(POINT pt, Sci_Position& pos, Sci_Position& on);
    LRESULT Handle(UINT msg, WPARAM w, LPARAM l);
    static LRESULT CALLBACK Proc(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);

    editor::Editor editor_;
    HWND overlay_ = nullptr;
    bool active_ = false;
    std::wstring folder_;
    bool webImages_ = false, reveal_ = true;
    COLORREF lineColor_ = 0;

    HDC dc_ = nullptr;
    HBITMAP bitmap_ = nullptr;
    DWORD* bits_ = nullptr;
    SIZE size_{};
    int dpi_ = 96, zoom_ = 0, pad_ = 8, stroke_ = 1, clipLeft_ = 0;
    int lineHeight_ = 0;
    float baseline_ = 0;
    ComPtr<ID2D1Factory> d2d_;
    ComPtr<IDWriteFactory> dwrite_;
    ComPtr<ID2D1DCRenderTarget> target_;
    ComPtr<ID2D1SolidColorBrush> brush_;
    std::map<Sci_Position, Table> tables_;
    std::vector<DrawnRow> drawn_;
    Edited edited_;
    std::vector<DrawnHeading> headings_;
    std::vector<DrawnCheckbox> checkboxes_;
    std::map<Sci_Position, Block> blocks_;
    std::vector<DrawnPicture> pictures_;
    Block lastMath_;                       // the last formulas that were valid, shown while they are being edited
    std::map<std::shared_ptr<const media::picture::Picture>, ComPtr<ID2D1Bitmap>> bitmaps_;  // of the pictures on screen
    std::optional<DrawnCaret> caret_;      // if the overlay shows it
    Range caretAt_{-1, -1};                // the anchor and the caret when it was last drawn
    bool caretOn_ = true, blinking_ = false;
    bool drawUnchecked_ = false, drawChecked_ = false;
    std::array<int, 6> headingScales_{100, 100, 100, 100, 100, 100};

    bool dragging_ = false, dragMoved_ = false, eatChar_ = false;
    POINT dragStart_{};
    // Repeated clicks. They select the word or line first clicked, even if the text moves after the first click.
    struct Clicks {
        int count = 0;                     // 1=position, 2=word, 3=line
        LONG time = 0;
        POINT at{};
        Sci_Position pos = 0;
        Sci_Position on = -1;              // position of the character first clicked, or -1 beside the text
        POINT shown{};                     // where pos was shown just before the press
        bool ours = false;                 // whether it was handled here instead of being passed to Scintilla
    };
    // These return whether the message was handled here instead of being passed to Scintilla.
    bool OnButtonDown(POINT pt, WPARAM keys);
    bool OnMouseMove(POINT pt);
    bool OnButtonUp(POINT pt);
    bool OnKeyDown(WPARAM key);
    bool OnTimer(WPARAM timer);
    void Release();
    bool OnPress(POINT pt);
    void OnRelease(POINT pt);
    static bool IsNear(POINT a, POINT b);  // close enough for a double-click
    POINT PointOf(Sci_Position pos) const;
    Range Unit(Sci_Position pos) const;    // the position, word or line containing pos, by the number of clicks
    Clicks clicks_;
    Sci_Position openAt_ = -1;             // where a double-click ended that may open a link
    Sci_Position pressedBox_ = -1;         // checkbox on which the button was pressed
    Range dragAnchor_;                     // range that always stays selected while dragging
};

}  // namespace overlay
