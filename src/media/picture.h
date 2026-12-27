// SPDX-License-Identifier: GPL-3.0-or-later
// Pictures in memory, and which of them to make next. Does not depend on Notepad++ or Direct2D.
#pragma once
#include <windows.h>
#include <objidl.h>

#include <functional>
#include <list>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace media::picture {

struct Picture {
    int width = 0, height = 0;
    std::vector<DWORD> pixels;  // rows from the top, 0xAARRGGBB with the color already multiplied by the alpha
};

// How a picture has to look
struct Look {
    bool dark = false;
    COLORREF back = 0, fore = 0;  // fore only for formulas
    int percent = 100;          // size
    int width = 0;              // the space there is. A wider picture is made to fit.
};
// What came of making a picture
struct Drawing {
    std::shared_ptr<const Picture> picture;  // null if it cannot be shown
    int natural = 0;                         // its width if it had not been made to fit
    bool unavailable = false;                // no picture of this kind can be made on this computer
};
enum class State { Unknown, Ready, Failed };
struct Result {
    State state = State::Unknown;            // Unknown if it was not made yet
    std::shared_ptr<const Picture> picture;  // may be of another width until the right one is ready
};

// Makes pictures one after another in the background and keeps them.
class Store {
public:
    // Makes the picture and calls done later from the message loop.
    using Make = void (*)(const std::wstring& source, const Look& look, std::function<void(const Drawing&)> done);
    explicit Store(Make make) : make_(make) {}
    // changed is called when a picture is ready or has failed.
    void Open(void (*changed)()) { changed_ = changed; }
    // make: whether to start making it if it is not there yet
    Result Find(const std::wstring& source, const Look& look, bool make);
    // Stops making pictures. Call when the plugin ends.
    void Close();

private:
    struct Entry {
        bool failed = false;
        int natural = 0;
        int width = 0;                       // for which it was made
        std::shared_ptr<const Picture> picture;
        unsigned long long used = 0;
    };
    struct Request {
        std::wstring key, source;
        Look look;
    };
    // What tells one picture from another
    static std::wstring Key(const std::wstring& source, const Look& look, int width);
    // Starts making the first picture asked for, unless one is being made.
    void MakeNext();
    // Keeps the picture that was made and goes on with the next.
    void Finish(const Drawing& drawing);
    // Forgets the pictures used longest ago if there are too many.
    void RemoveOld();

    Make make_;
    void (*changed_)() = nullptr;
    std::map<std::wstring, Entry> entries_;
    std::list<Request> requests_;            // the first one is being made if busy_
    bool busy_ = false, unavailable_ = false;
    unsigned long long time_ = 0;
};

// Reads a picture file with the decoders of Windows. Returns no picture if it cannot be read.
Drawing Decode(IStream* file, const Look& look);

}  // namespace media::picture
