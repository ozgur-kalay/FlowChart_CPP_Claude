#include "text/rich_text.hpp"

#include <algorithm>

namespace
{
    bool SameColour(const std::optional<Color>& a, const std::optional<Color>& b)
    {
        if (a.has_value() != b.has_value())
            return false;
        return !a || (a->r == b->r && a->g == b->g && a->b == b->b && a->a == b->a);
    }
}

bool CharStyle::operator==(const CharStyle& o) const
{
    return bold == o.bold && italic == o.italic && underline == o.underline && strike == o.strike &&
           SameColour(colour, o.colour) && size == o.size;
}

namespace RichText
{
    std::vector<CharStyle> Expand(int length, const std::vector<StyleRun>& runs)
    {
        std::vector<CharStyle> styles(static_cast<size_t>(std::max(0, length)));
        for (const StyleRun& r : runs)
            for (int i = std::max(0, r.start); i < std::min(r.end, length); ++i)
                styles[static_cast<size_t>(i)] = r.style;
        return styles;
    }

    std::vector<StyleRun> Compress(const std::vector<CharStyle>& styles)
    {
        std::vector<StyleRun> runs;
        const int n = static_cast<int>(styles.size());
        int i = 0;
        while (i < n)
        {
            int j = i + 1;
            while (j < n && styles[static_cast<size_t>(j)] == styles[static_cast<size_t>(i)])
                ++j;
            if (!styles[static_cast<size_t>(i)].IsDefault())
                runs.push_back({ i, j, styles[static_cast<size_t>(i)] });
            i = j;
        }
        return runs;
    }

    CharStyle StyleAt(const std::vector<StyleRun>& runs, int index)
    {
        for (const StyleRun& r : runs)
            if (index >= r.start && index < r.end)
                return r.style;
        return {};
    }

    void Insert(std::string& text, std::vector<StyleRun>& runs, int pos, const std::string& s, const CharStyle& style)
    {
        pos = std::clamp(pos, 0, static_cast<int>(text.size()));
        std::vector<CharStyle> styles = Expand(static_cast<int>(text.size()), runs);
        styles.insert(styles.begin() + pos, s.size(), style);
        text.insert(static_cast<size_t>(pos), s);
        runs = Compress(styles);
    }

    void Erase(std::string& text, std::vector<StyleRun>& runs, int start, int end)
    {
        const int n = static_cast<int>(text.size());
        start = std::clamp(start, 0, n);
        end = std::clamp(end, start, n);
        std::vector<CharStyle> styles = Expand(n, runs);
        styles.erase(styles.begin() + start, styles.begin() + end);
        text.erase(static_cast<size_t>(start), static_cast<size_t>(end - start));
        runs = Compress(styles);
    }

    void Modify(int length, std::vector<StyleRun>& runs, int start, int end, const std::function<void(CharStyle&)>& change)
    {
        std::vector<CharStyle> styles = Expand(length, runs);
        for (int i = std::max(0, start); i < std::min(end, length); ++i)
            change(styles[static_cast<size_t>(i)]);
        runs = Compress(styles);
    }

    bool All(int length, const std::vector<StyleRun>& runs, int start, int end,
             const std::function<bool(const CharStyle&)>& test)
    {
        start = std::max(0, start);
        end = std::min(end, length);
        if (start >= end)
            return false;
        const std::vector<CharStyle> styles = Expand(length, runs);
        for (int i = start; i < end; ++i)
            if (!test(styles[static_cast<size_t>(i)]))
                return false;
        return true;
    }
}
