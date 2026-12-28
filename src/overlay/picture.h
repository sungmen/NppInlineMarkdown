// SPDX-License-Identifier: GPL-3.0-or-later
// Diagrams, formulas and images, drawn over the lines of their source and the space made below it
#pragma once
#include <windows.h>

#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "media/picture.h"
#include "overlay/canvas.h"

namespace overlay::picture {

class Pictures {
public:
    // askSpace is called when the space below a line has to change before its pictures can be drawn.
    Pictures(canvas::Canvas& canvas, std::function<void()> askSpace) : canvas_(canvas), askSpace_(std::move(askSpace)) {}

    // Folder of the document, for the images in it
    void SetFolder(const std::wstring& folder) { folder_ = folder; }
    // Whether to load images from the web
    void SetWebImages(bool on) { webImages_ = on; }

    // Rows of space needed below a line for the diagram, formula or image that ends there, or -1 if that is not known yet.
    // Formulas and images are below their source, not in place of it, if one of the lines from..to is theirs.
    int SpaceBelow(Sci_Position line, Sci_Position from, Sci_Position to);
    // Last line of the diagram, formula or images with this line, or the line itself
    Sci_Position BlockEnd(Sci_Position line);

    // Forgets what the lines have, because the text has changed.
    void Forget() { blocks_.clear(); }
    // Forgets the last formulas too.
    void Reset() {
        Clear();
        Forget();
        lastMath_ = {};
    }
    void Clear() { drawn_.clear(); }
    bool IsEmpty() const { return drawn_.empty(); }
    // Finds out where to draw the pictures of the block with this line. Returns the last line of the block, or -1 if the line is not in one.
    Sci_Position Layout(Sci_Position line);
    // Draws what Layout found.
    void Draw();
    // A click leads to the line of code below the pointer, or to the image at the pointer. on: position of that image, or -1
    bool HitTest(POINT pt, Sci_Position& pos, Sci_Position& on) const;
    // Releases the bitmaps of pictures that are not on the screen any more, or all of them.
    void ReleaseUnused();
    void ReleaseBitmaps() { bitmaps_.clear(); }

private:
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
        canvas::ComPtr<IDWriteTextLayout> text;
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
    struct Drawn {
        Sci_Position first = 0, last = 0;
        int top = 0, bottom = 0;
        std::vector<Cover> covers;         // what it hides of the editor
        std::vector<Placed> placed;        // on the screen
    };

    // The block with this line, or null
    Block* FindBlock(Sci_Position line);
    // The block with this line, if it is of that kind
    std::optional<Block> ReadCode(const markdown::Source& source, int line) const;
    std::optional<Block> ReadMath(const markdown::Source& source, int line) const;
    std::optional<Block> ReadImages(const markdown::Source& source, int line) const;
    // How the pictures of a block have to look, and the width there is for them
    media::picture::Look LookOf(const Block& block) const;
    // Prepares the text of an image that is missing.
    void LayoutMissing(Placed& image, const std::wstring& text) const;
    // Finds the pictures of a block and arranges them. draw: whether to start making those that are not there yet.
    // below: whether they are shown below the source instead of in its place
    Sized Measure(const Block& block, bool draw, bool below);
    // Puts the pictures side by side as in a web page, and returns their height.
    float Arrange(const Block& block, std::vector<Placed>& placed, float room) const;
    // Asks for the space that the pictures need, or makes do with the rows there are. Returns whether they can be drawn now.
    bool FitSpace(Block& block, Sized& sized, bool& below, int space);
    // Moves the pictures to their place on the screen. start: position where the block starts
    void Place(Drawn& drawn, const Block& block, const Sized& sized, Sci_Position start) const;
    // Finds out what to hide of the source. The marks of a quote or list to the left stay visible.
    void CoverSource(Drawn& drawn, const Block& block, bool below) const;
    int SourceLeft(const Block& block, Sci_Position line) const;  // x coordinate where the marks of its quote or list end
    void Draw(const Drawn& p);

    canvas::Canvas& canvas_;
    std::function<void()> askSpace_;
    std::wstring folder_;
    bool webImages_ = false;
    std::map<Sci_Position, Block> blocks_;  // by first line
    std::vector<Drawn> drawn_;
    Block lastMath_;                       // the last formulas that were valid, shown while they are being edited
    std::map<std::shared_ptr<const media::picture::Picture>, canvas::ComPtr<ID2D1Bitmap>> bitmaps_;  // of the pictures on screen
};

}  // namespace overlay::picture
