// SPDX-License-Identifier: GPL-3.0-or-later
#include "overlay/picture.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <utility>

#include "common/encoding.h"
#include "editor/space.h"
#include "link/address.h"
#include "link/open.h"
#include "markdown/fence.h"
#include "markdown/image.h"
#include "markdown/markdown.h"
#include "markdown/paragraph.h"
#include "media/browser.h"
#include "media/image.h"
#include "overlay/selection.h"
#include "overlay/text.h"
#include "settings/theme.h"

namespace overlay::picture {

std::optional<Pictures::Block> Pictures::ReadCode(const markdown::Source& source, int line) const {
    const markdown::fence::CodeBlock found = markdown::fence::FindCodeBlock(source, line);
    if (found.first < 0) return {};
    const bool math = found.language == "math";
    Block block{.first = found.first, .last = found.last, .kind = math ? Block::Math : Block::Diagram, .code = true, .columns = {found.column}};
    if (found.closed && (math || found.language == "mermaid") && found.text.find_first_not_of(" \t\r\n") != std::string::npos)
        block.items.push_back({.source = common::encoding::ToWide(found.text, canvas_.CodePage())});
    return block;
}

std::optional<Pictures::Block> Pictures::ReadMath(const markdown::Source& source, int line) const {
    markdown::paragraph::MathLines math = markdown::paragraph::FindMath(source, line, *canvas_.references);
    if (math.first < 0) return {};
    Block block{.first = math.first, .last = math.last, .kind = Block::Math, .columns = std::move(math.columns)};
    for (const std::string& formula : math.formulas) block.items.push_back({.source = common::encoding::ToWide(formula, canvas_.CodePage()), .newRow = true});
    return block;
}

std::optional<Pictures::Block> Pictures::ReadImages(const markdown::Source& source, int line) const {
    const markdown::image::ImageLines images = markdown::image::FindImages(source, line, *canvas_.references);
    if (images.first < 0) return {};
    const auto codepage = canvas_.CodePage();
    Block block{.first = images.first, .last = images.last, .kind = Block::Image, .columns = images.columns};
    for (const markdown::image::Image& image : images.images) {
        const link::address::Target target = link::address::Parse(common::encoding::ToWide(image.address, codepage));
        Item item{.text = common::encoding::ToWide(image.text, codepage), .line = image.line, .column = image.column, .space = image.space, .newRow = image.newRow};
        item.fromWeb = webImages_ && link::address::IsSecure(target);
        if (item.fromWeb) item.source = target.address;
        else if (target.kind == link::address::Kind::File && !folder_.empty()) item.source = link::open::PathOf(folder_, target);
        block.items.push_back(std::move(item));
    }
    if (std::all_of(block.items.begin(), block.items.end(), [](const Item& item) { return item.source.empty(); })) block.items.clear();
    return block;
}

Pictures::Block* Pictures::FindBlock(Sci_Position line) {
    const int state = canvas_.State(line);
    const bool code = markdown::InCode(state) || (line > 0 && markdown::InCode(canvas_.State(line - 1)));
    auto it = blocks_.upper_bound(line);
    if (it != blocks_.begin() && line <= std::prev(it)->second.last) return &std::prev(it)->second;

    const markdown::Source source = canvas_.Source();
    const auto number = static_cast<int>(line);
    std::optional<Block> block = code ? ReadCode(source, number) : ReadMath(source, number);
    if (!block && !code) block = ReadImages(source, number);
    return block ? &(blocks_[block->first] = std::move(*block)) : nullptr;
}

int Pictures::SourceLeft(const Block& block, Sci_Position line) const {
    if (!block.code) {
        const int column = block.columns[static_cast<size_t>(line - block.first)];
        return column ? std::max(canvas_.clipLeft, static_cast<int>(canvas_(SCI_POINTXFROMPOSITION, 0, canvas_(SCI_POSITIONFROMLINE, static_cast<uptr_t>(line)) + column))) : canvas_.clipLeft;
    }
    const Sci_Position begin = canvas_(SCI_POSITIONFROMLINE, static_cast<uptr_t>(line)), end = canvas_(SCI_GETLINEENDPOSITION, static_cast<uptr_t>(line));
    Sci_Position at = begin;
    for (; at < end; ++at) {
        const auto style = static_cast<int>(canvas_(SCI_GETSTYLEAT, static_cast<uptr_t>(at)) & 0xFF);
        if (style >= markdown::Code && style <= markdown::CodeLang) break;
    }
    return at == begin ? canvas_.clipLeft : std::max(canvas_.clipLeft, static_cast<int>(canvas_(SCI_POINTXFROMPOSITION, 0, at)));
}

float Pictures::Arrange(const Block& block, std::vector<Placed>& placed, float room) const {
    const auto gap = static_cast<float>(std::max(1, canvas_.pad / 2));
    float x = 0, top = 0, height = 0;
    size_t first = 0;  // of the row
    const auto endRow = [&](size_t next) {
        for (size_t i = first; i < next; ++i) placed[i].top = top + height - placed[i].height;  // on the same line of text
        first = next;
    };
    for (size_t i = 0; i < placed.size(); ++i) {
        Placed& p = placed[i];
        const float scale = std::min(1.f, room / p.width);
        if (p.picture) p.height *= scale;
        p.width *= scale;
        const float before = i > first && block.items[i].space ? gap : 0;
        if (i > first && (block.items[i].newRow || x + before + p.width > room)) {
            endRow(i);
            top += height + gap;
            x = height = 0;
        } else {
            x += before;
        }
        p.left = x;
        x += p.width;
        height = std::max(height, p.height);
    }
    endRow(placed.size());
    return top + height;
}

// How the pictures of a block have to look, and the width there is for them
media::picture::Look Pictures::LookOf(const Block& block) const {
    const auto back = static_cast<COLORREF>(canvas_(SCI_STYLEGETBACK, STYLE_DEFAULT));
    const int points = std::max(1, static_cast<int>(canvas_(SCI_STYLEGETSIZE, STYLE_DEFAULT)));
    const int indent = static_cast<int>(canvas_(SCI_POINTXFROMPOSITION, 0, canvas_(SCI_POSITIONFROMLINE, block.first) + block.columns[0]) + canvas_(SCI_GETXOFFSET));
    media::picture::Look look;
    look.dark = block.kind == Block::Diagram && settings::theme::IsDark(back);
    look.back = back;
    look.percent = std::clamp(MulDiv(canvas_.dpi * 100 / 96, points + canvas_.zoom, points), 40, 400);
    if (block.kind == Block::Math) {
        look.fore = static_cast<COLORREF>(canvas_(SCI_STYLEGETFORE, STYLE_DEFAULT));
        look.percent = std::clamp(MulDiv(canvas_.dpi * 100, points + canvas_.zoom, 72 * 16), 40, 400);  // as large as the text
    }
    look.width = std::max(canvas_.pad * 8, static_cast<int>(canvas_.size.cx) - indent - canvas_.pad);
    return look;
}

// Shows the text of an image that is missing.
void Pictures::LayoutMissing(Placed& image, const std::wstring& text) const {
    image.width = image.height = static_cast<float>(canvas_.lineHeight);
    if (text.empty() || !(image.text = text::MakeLayout(canvas_, text))) return;
    text::SetFont(canvas_, image.text.Get(), markdown::Link, false, {0, static_cast<UINT32>(text.size())});
    text::SetLines(canvas_, image.text.Get());
    DWRITE_TEXT_METRICS metrics{};
    image.text->GetMetrics(&metrics);
    image.width = std::max(1.f, metrics.widthIncludingTrailingWhitespace);
}

Pictures::Sized Pictures::Measure(const Block& block, bool draw, bool below) {
    Sized sized;
    const media::picture::Look look = LookOf(block);
    sized.room = static_cast<float>(look.width);
    sized.known = true;
    bool any = false, all = true;
    std::vector<Placed> placed;
    for (const Item& item : block.items) {
        const media::picture::Result made = item.source.empty() ? media::picture::Result{media::picture::State::Failed, nullptr}
                                           : block.kind == Block::Image ? media::image::Find(item.source, item.fromWeb, look, draw)
                                           : block.kind == Block::Math  ? media::browser::g_formulas.Find(item.source, look, draw)
                                                                        : media::browser::g_diagrams.Find(item.source, look, draw);
        sized.known = sized.known && made.state != media::picture::State::Unknown;
        any = any || made.picture;
        all = all && made.picture;
        Placed one{.picture = made.picture};
        if (block.kind == Block::Image) one.pos = canvas_(SCI_POSITIONFROMLINE, static_cast<uptr_t>(item.line)) + item.column;
        if (one.picture) {
            one.width = static_cast<float>(one.picture->width);
            one.height = static_cast<float>(one.picture->height);
        }
        placed.push_back(std::move(one));
    }
    if (block.kind == Block::Math && !all) {
        // While a formula is being typed it is often not valid, so keep the last one instead of moving the text below each time.
        if (below && &block != &lastMath_ && lastMath_.first == block.first && !lastMath_.items.empty()) {
            lastMath_.last = block.last;
            lastMath_.columns = block.columns;
            return Measure(lastMath_, false, true);
        }
        return sized;
    }
    if (!sized.known || !any) return sized;
    for (size_t i = 0; i < placed.size(); ++i)
        if (!placed[i].picture) LayoutMissing(placed[i], block.items[i].text);
    if (block.kind == Block::Math && draw && below) lastMath_ = block;
    sized.height = Arrange(block, placed, sized.room);
    sized.placed = std::move(placed);
    for (Sci_Position l = block.first; l <= block.last; ++l) sized.rows += static_cast<int>(canvas_(SCI_WRAPCOUNT, static_cast<uptr_t>(l)));
    const int height = static_cast<int>(sized.height) + 2 * canvas_.pad;
    sized.space = std::max(0, (height + canvas_.lineHeight - 1) / canvas_.lineHeight - (below ? 0 : sized.rows));
    return sized;
}

int Pictures::SpaceBelow(Sci_Position line, Sci_Position from, Sci_Position to) {
    if (!canvas_.size.cx) return -1;
    const Block* block = FindBlock(line);
    if (!block || line != block->last || block->items.empty()) return 0;
    const Sized sized = Measure(*block, false, block->kind != Block::Diagram && from <= block->last && to >= block->first);
    return sized.known ? sized.space : -1;
}

Sci_Position Pictures::BlockEnd(Sci_Position line) {
    const Block* block = FindBlock(line);
    return block ? block->last : line;
}

// Asks for the space that the pictures need, or makes do with the rows there are. Returns whether they can be drawn now.
bool Pictures::FitSpace(Block& block, Sized& sized, bool& below, int space) {
    if (space != sized.space) {
        // Make the space first. If that is not possible, such as in the other view of the document, the pictures are made to fit.
        const bool ask = block.asked != sized.space;
        block.asked = sized.space;
        if (ask) askSpace_();
        // Until then, such as while a mouse button is down, and while the caret is there in the other view, they stay where they are.
        Sized other = block.kind == Block::Diagram ? Sized{} : Measure(block, true, !below);
        if (!other.placed.empty() && other.space == space) {
            sized = std::move(other);
            below = !below;
        } else if (ask) {
            return false;
        }
    }
    return !below || space;
}

// start: position where the block starts
void Pictures::Place(Drawn& drawn, const Block& block, const Sized& sized, Sci_Position start) const {
    const float scale = std::min(1.f, static_cast<float>(drawn.bottom - drawn.top) / sized.height);
    const auto left = static_cast<float>(canvas_(SCI_POINTXFROMPOSITION, 0, start + block.columns[0]));
    const int free = drawn.bottom - drawn.top - static_cast<int>(sized.height * scale);
    const bool math = block.kind == Block::Math;
    const auto top = static_cast<float>(drawn.top + std::clamp(free / 2, 0, math ? free : canvas_.pad));
    drawn.placed = sized.placed;
    const bool centered = math && !markdown::InList(canvas_.State(block.first));
    for (Placed& p : drawn.placed) {  // to whole pixels, so that a picture in its own size stays sharp
        if (centered) p.left = std::max(0.f, sized.room - p.width * scale) / 2 / scale;
        p.left = std::floor(left + p.left * scale);
        p.top = std::floor(top + p.top * scale);
        p.width = std::max(1.f, std::floor(p.width * scale));
        p.height = std::max(1.f, std::floor(p.height * scale));
    }
}

// The marks of a quote or list to the left stay visible.
void Pictures::CoverSource(Drawn& drawn, const Block& block, bool below) const {
    int y = drawn.top;
    for (Sci_Position l = block.first; l <= block.last && !below; ++l) {
        drawn.covers.push_back({y, y + canvas_.lineHeight, SourceLeft(block, l)});
        const int next = y + canvas_.lineHeight * static_cast<int>(canvas_(SCI_WRAPCOUNT, static_cast<uptr_t>(l)));
        drawn.covers.push_back({y + canvas_.lineHeight, next, canvas_.clipLeft});
        y = next;
    }
    drawn.covers.push_back({y, drawn.bottom, canvas_.clipLeft});
}

Sci_Position Pictures::Layout(Sci_Position line) {
    Block* block = FindBlock(line);
    if (!block || (!block->code && block->items.empty())) return -1;
    // While the caret is in the block, its source is shown, and formulas and images are below it.
    bool below = selection::Touches(canvas_, block->first, block->last);
    if (block->items.empty() || (below && block->kind == Block::Diagram)) return block->last;
    for (Sci_Position l = block->first; l <= block->last; ++l)
        if (!canvas_(SCI_GETLINEVISIBLE, static_cast<uptr_t>(l))) return block->last;
    Sized sized = Measure(*block, true, below);
    if (sized.placed.empty()) return block->last;
    const int space = canvas_(SCI_ANNOTATIONGETVISIBLE) ? editor::space::Rows(canvas_, block->last) : 0;
    if (!FitSpace(*block, sized, below, space)) return block->last;

    Drawn drawn;
    drawn.first = block->first;
    drawn.last = block->last;
    const Sci_Position start = canvas_(SCI_POSITIONFROMLINE, static_cast<uptr_t>(block->first));
    const int first = static_cast<int>(canvas_(SCI_POINTYFROMPOSITION, 0, start));
    drawn.top = first + (below ? sized.rows : 0) * canvas_.lineHeight;
    drawn.bottom = first + (sized.rows + std::max(0, space)) * canvas_.lineHeight;
    Place(drawn, *block, sized, start);
    CoverSource(drawn, *block, below);
    drawn_.push_back(std::move(drawn));
    return block->last;
}

void Pictures::Draw() {
    for (const Drawn& p : drawn_) Draw(p);
}

void Pictures::ReleaseUnused() {
    std::erase_if(bitmaps_, [&](const auto& bitmap) {
        return std::none_of(drawn_.begin(), drawn_.end(), [&](const Drawn& p) {
            return std::any_of(p.placed.begin(), p.placed.end(), [&](const Placed& one) { return one.picture == bitmap.first; });
        });
    });
}

void Pictures::Draw(const Drawn& p) {
    for (const Cover& c : p.covers) canvas_.Cover(c.top, c.bottom, c.left);
    canvas_.Fill(static_cast<float>(canvas_.clipLeft), static_cast<float>(p.top), static_cast<float>(canvas_.size.cx), static_cast<float>(p.bottom),
                 static_cast<COLORREF>(canvas_(SCI_STYLEGETBACK, STYLE_DEFAULT)));
    canvas_.target->PushAxisAlignedClip(D2D1::RectF(static_cast<float>(canvas_.clipLeft), static_cast<float>(p.top), static_cast<float>(canvas_.size.cx),
                                                     static_cast<float>(p.bottom)), D2D1_ANTIALIAS_MODE_ALIASED);
    for (const Placed& one : p.placed) {
        const D2D1_RECT_F area = D2D1::RectF(one.left, one.top, one.left + one.width, one.top + one.height);
        if (one.text) {
            canvas_.brush->SetColor(canvas::Color(static_cast<COLORREF>(canvas_(SCI_STYLEGETFORE, markdown::Link))));
            canvas_.target->PushAxisAlignedClip(area, D2D1_ANTIALIAS_MODE_ALIASED);
            canvas_.target->DrawTextLayout({one.left, one.top}, one.text.Get(), canvas_.brush.Get());
            canvas_.target->PopAxisAlignedClip();
        }
        if (!one.picture) continue;
        const auto& [width, height, pixels] = *one.picture;
        auto& bitmap = bitmaps_[one.picture];
        if (!bitmap) {
            const D2D1_SIZE_U size{static_cast<UINT32>(width), static_cast<UINT32>(height)};
            const auto props = D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));
            if (FAILED(canvas_.target->CreateBitmap(size, pixels.data(), size.width * sizeof(DWORD), props, &bitmap))) continue;
        }
        canvas_.target->DrawBitmap(bitmap.Get(), area, 1, one.width == static_cast<float>(width) ? D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR
                                                                                                  : D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
    }
    canvas_.target->PopAxisAlignedClip();
}

bool Pictures::HitTest(POINT pt, Sci_Position& pos, Sci_Position& on) const {
    for (const Drawn& p : drawn_) {
        const auto cover = std::find_if(p.covers.begin(), p.covers.end(), [&](const Cover& c) { return pt.y >= c.top && pt.y < c.bottom; });
        if (cover == p.covers.end()) continue;
        if (pt.x < cover->left) return false;
        pos = std::clamp<Sci_Position>(canvas_(SCI_POSITIONFROMPOINT, static_cast<uptr_t>(pt.x), pt.y), canvas_(SCI_POSITIONFROMLINE, static_cast<uptr_t>(p.first)),
                                       canvas_(SCI_GETLINEENDPOSITION, static_cast<uptr_t>(p.last)));
        on = -1;
        if (p.placed[0].pos < 0) return true;
        pos = p.placed[0].pos;
        const auto x = static_cast<float>(pt.x), y = static_cast<float>(pt.y);
        for (const Placed& one : p.placed)
            if (x >= one.left && x < one.left + one.width && y >= one.top && y < one.top + one.height) pos = on = one.pos;
        return true;
    }
    return false;
}

}  // namespace overlay::picture
