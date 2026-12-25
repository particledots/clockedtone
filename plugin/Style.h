// Colours, fonts and small drawing helpers of the "gold sections" panel, copied from particledots' dotriaconta-tone 0.31.1, which
// took them from Anamnesis (github.com/particledots/Anamnesis-): black panel, gold hairline frames and flow lines,
// cream knob caps on black skirts, blue lamps meaning on or chosen. Fonts: Space Grotesk and Marcellus (OFL, see Fonts/).

#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <CTFontData.h>
#include <map>
#include <tuple>

namespace PdStyle
{
    inline juce::Colour panel()     { return juce::Colour(0xff0b0b0c); }
    inline juce::Colour gold()      { return juce::Colour(0xffb08d57); }   // frames, lines, outlines
    inline juce::Colour goldText()  { return juce::Colour(0xffd4b27a); }   // the title, section and row titles
    inline juce::Colour text()      { return juce::Colour(0xffe8e1d0); }   // labels, chosen settings
    inline juce::Colour muted()     { return juce::Colour(0xffa39886); }   // values, choices not chosen
    inline juce::Colour faint()     { return juce::Colour(0xff5e574b); }
    inline juce::Colour lamp()      { return juce::Colour(0xff4c9bff); }   // on / chosen / playing now
    inline juce::Colour lampFill()  { return juce::Colour(0xff1b3a66); }
    inline juce::Colour rec()       { return juce::Colour(0xffe0605a); }   // the one other colour: recording
    inline juce::Colour recFill()   { return juce::Colour(0xff4a1c1a); }
    inline juce::Colour cell()      { return juce::Colour(0xff1a1917); }   // a step that is in use
    inline juce::Colour skirt()     { return juce::Colour(0xff121212); }
    inline juce::Colour skirtLine() { return juce::Colour(0xff2e2a22); }
    inline juce::Colour cap()       { return juce::Colour(0xffe9e2d2); }
    inline juce::Colour capLine()   { return juce::Colour(0xffbfb6a2); }
    inline juce::Colour pointer()   { return juce::Colour(0xff161514); }
    inline juce::Colour menu()      { return juce::Colour(0xff16161a); }

    inline constexpr float dimAlpha = 0.38f;   // a control that does nothing at the moment

    // Laying out text is the slow part of drawing it, and the window shows the same few words again and again: laid-out lines are kept
    // (window thread only) as long as a window is open.
    struct LaidOut { juce::GlyphArrangement glyphs; float width = 0.0f; };

    struct Faces
    {
        juce::Typeface::Ptr regular = load(CTFontData::SpaceGroteskRegular_ttf, CTFontData::SpaceGroteskRegular_ttfSize);
        juce::Typeface::Ptr medium  = load(CTFontData::SpaceGroteskMedium_ttf, CTFontData::SpaceGroteskMedium_ttfSize);
        juce::Typeface::Ptr title   = load(CTFontData::MarcellusRegular_ttf, CTFontData::MarcellusRegular_ttfSize);
        std::map<std::tuple<juce::String, void*, float, float>, LaidOut> lines;
        static juce::Typeface::Ptr load(const char* data, int size) { return juce::Typeface::createSystemTypefaceFor(data, (size_t) size); }
    };

    inline juce::Font make(juce::Typeface::Ptr face, float size, float spacing)
    {
        juce::FontOptions o = face != nullptr ? juce::FontOptions(face) : juce::FontOptions();
        juce::Font f(o.withPointHeight(size));
        if (spacing > 0.0f) f = f.withExtraKerningFactor(spacing / f.getHeight());
        return f;
    }
    // size = point size; spacing = extra space between letters, in the same units
    inline juce::Font font(float size, float spacing = 0.0f, bool medium = false)
    {
        juce::SharedResourcePointer<Faces> faces; // (the look-and-feel holds one, so the files are read once per open window)
        return make(medium ? faces->medium : faces->regular, size, spacing);
    }
    inline juce::Font titleFont(float size, float spacing)
    {
        juce::SharedResourcePointer<Faces> faces;
        return make(faces->title, size, spacing);
    }

    inline const LaidOut& layOut(Faces& cache, const juce::String& s, const juce::Font& f)
    {
        if (cache.lines.size() > 3000) cache.lines.clear();
        const std::tuple<juce::String, void*, float, float> key{s, f.getTypefacePtr().get(), f.getHeight(), f.getExtraKerningFactor()};
        auto it = cache.lines.find(key);
        if (it == cache.lines.end())
        {
            LaidOut l;
            l.glyphs.addLineOfText(f, s, 0.0f, 0.0f);
            l.width = l.glyphs.getBoundingBox(0, -1, true).getWidth();
            it = cache.lines.emplace(key, std::move(l)).first;
        }
        return it->second;
    }

    inline float widthOf(const juce::String& s, const juce::Font& f) 
    {
        juce::SharedResourcePointer<Faces> faces;
        return layOut(*faces, s, f).width;
    }

    // the given size, or a smaller one if the text would not fit in `room` (never below `least` x the size)
    inline juce::Font fitted(const juce::String& s, float room, float size, float spacing, bool medium = false, float least = 0.72f)
    {
        float z = size, sp = spacing;
        auto f = font(z, sp, medium);
        while (widthOf(s, f) > room && z > size * least)
        {
            z -= size * 0.025f;
            sp = juce::jmax(0.0f, sp - spacing * 0.06f);
            f = font(z, sp, medium);
        }
        return f;
    }

    // text on the baseline y, centred on x (or starting / ending at x)
    inline void textAt(juce::Graphics& g, const juce::String& s, const juce::Font& f, float x, float y, juce::Colour c,
                       juce::Justification just = juce::Justification::centred)
    {
        juce::SharedResourcePointer<Faces> faces;
        const auto& line = layOut(*faces, s, f);
        const float w = line.width;
        const float left = just == juce::Justification::centredLeft ? x : just == juce::Justification::centredRight ? x - w : x - w * 0.5f;
        g.setColour(c);
        line.glyphs.draw(g, juce::AffineTransform::translation(left, y));
    }

    // lit = blue with a soft halo; off = a thin ring
    inline void drawLamp(juce::Graphics& g, float cx, float cy, bool lit, float r, juce::Colour on = lamp())
    {
        if (lit)
        {
            g.setColour(on.withMultipliedAlpha(0.22f));
            g.fillEllipse(cx - r * 2.1f, cy - r * 2.1f, r * 4.2f, r * 4.2f);
            g.setColour(on);
            g.fillEllipse(cx - r, cy - r, r * 2.0f, r * 2.0f);
        }
        else
        {
            g.setColour(muted());
            g.drawEllipse(cx - r + 0.3f, cy - r + 0.3f, r * 2.0f - 0.6f, r * 2.0f - 0.6f, juce::jmax(0.8f, r * 0.34f));
        }
    }

    // A section frame: gold hairline with its title set into the top line. s = window scale.
    inline void drawFrame(juce::Graphics& g, juce::Rectangle<float> r, const juce::String& title, float s)
    {
        const auto f = font(10.5f * s, 1.8f * s);
        const float tw = widthOf(title, f);
        juce::Path p;
        p.addRoundedRectangle(r.reduced(0.5f), 10.0f * s);
        {
            juce::Graphics::ScopedSaveState save(g);
            g.excludeClipRegion(juce::Rectangle<float>(r.getX() + 12.0f * s, r.getY() - 6.0f * s, tw + 12.0f * s, 12.0f * s).toNearestInt());
            g.setColour(gold());
            g.strokePath(p, juce::PathStrokeType(0.9f * juce::jmax(1.0f, s)));
        }
        textAt(g, title, f, r.getX() + 18.0f * s, r.getY() + 3.8f * s, goldText(), juce::Justification::centredLeft);
    }

    // The header line, in design units (window at 100 %): the title in Marcellus between two ornament lines,
    // PARTICLEDOTS at the left. The check program measures the drawn pixels against this.
    struct Header
    {
        float centre, y;            // the title's centre and the ornament lines' height
        float size, spacing;        // the title's font
        float titleLeft, titleRight;
        float lineLeft, lineRight;  // outer ends of the ornament lines; they stop 12 units short of the title
        float brandLeft;
    };
    inline constexpr const char* kTitle = "Clocked Tone";
    inline Header header()
    {
        Header h;
        h.centre = 620.0f;
        h.y = 23.0f;
        h.size = 24.0f;
        h.spacing = 3.5f;
        const float w = widthOf(kTitle, titleFont(h.size, h.spacing)) - h.spacing;
        h.titleLeft = h.centre - w * 0.5f;
        h.titleRight = h.centre + w * 0.5f;
        h.lineLeft = h.titleLeft - 72.0f;
        h.lineRight = h.titleRight + 72.0f;
        h.brandLeft = 18.0f;
        return h;
    }
}
