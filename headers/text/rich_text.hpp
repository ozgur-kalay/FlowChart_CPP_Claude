#pragma once

#include <raylib.h>

#include <functional>
#include <optional>
#include <string>
#include <vector>

// Rich text (Phase 11c-1): per-character style stored as runs over the plain text.
// Characters outside every run use the default style (the section's size, the object's text colour).

// Text alignment in its area (11c-2). Unset = the object's default (TextLayout::HAlignOf / VAlignOf).
enum class HAlign { Left, Centre, Right, Justify };
enum class VAlign { Top, Middle, Bottom };

enum class FontFace : int
{
    Regular = 0,
    Bold,
    Italic,
    BoldItalic,
};

struct CharStyle
{
    bool bold = false;
    bool italic = false;
    bool underline = false;
    bool strike = false;
    std::optional<Color> colour; // unset = the object's text colour
    std::optional<int> size;     // world px; unset = the section's size

    FontFace Face() const
    {
        return bold ? (italic ? FontFace::BoldItalic : FontFace::Bold) : (italic ? FontFace::Italic : FontFace::Regular);
    }
    bool IsDefault() const { return !bold && !italic && !underline && !strike && !colour && !size; }
    bool operator==(const CharStyle& o) const;
};

struct StyleRun
{
    int start = 0; // [start, end) into the text
    int end = 0;
    CharStyle style;

    bool operator==(const StyleRun& o) const { return start == o.start && end == o.end && style == o.style; }
};

namespace RichText
{
    // One style per character, and back (adjacent equal styles merge; default-style stretches are dropped).
    std::vector<CharStyle> Expand(int length, const std::vector<StyleRun>& runs);
    std::vector<StyleRun> Compress(const std::vector<CharStyle>& styles);

    CharStyle StyleAt(const std::vector<StyleRun>& runs, int index); // default if outside every run

    // Edits that keep the runs in step with the text.
    void Insert(std::string& text, std::vector<StyleRun>& runs, int pos, const std::string& s, const CharStyle& style);
    void Erase(std::string& text, std::vector<StyleRun>& runs, int start, int end);
    void Modify(int length, std::vector<StyleRun>& runs, int start, int end, const std::function<void(CharStyle&)>& change);

    // Does every character in [start, end) pass `test`? (false for an empty range)
    bool All(int length, const std::vector<StyleRun>& runs, int start, int end,
             const std::function<bool(const CharStyle&)>& test);
}
