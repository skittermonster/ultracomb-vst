#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace ultracomb {

namespace Colors {
    inline const juce::Colour bgOuter       { 0xFF0E0F12 };
    inline const juce::Colour bgVignette    { 0xFF171721 };
    inline const juce::Colour cardBg        { 0xFF141518 };
    inline const juce::Colour cardBgLight   { 0xFF1B1C20 };
    inline const juce::Colour cardHeader    { 0xFF18191D };
    inline const juce::Colour insetBg       { 0xFF0D0E11 };
    inline const juce::Colour graphBg       { 0xFF0D1416 };
    inline const juce::Colour border        { 0xFF282A30 };
    inline const juce::Colour borderBright  { 0xFF3A3E48 };

    inline const juce::Colour cyan          { 0xFF8BF5F5 };
    inline const juce::Colour cyanBright    { 0xFFB0FFFF };
    inline const juce::Colour cyanDim       { 0xFF3E8C8E };
    inline const juce::Colour cyanFill      { 0x1E8BF5F5 };
    inline const juce::Colour logoLeft      { 0xFF9AFBF0 };
    inline const juce::Colour logoRight     { 0xFF96D7FF };

    inline const juce::Colour trackDark     { 0xFF2A2C32 };
    inline const juce::Colour trackMid      { 0xFF474A52 };
    inline const juce::Colour textPrimary   { 0xFFE6E9EF };
    inline const juce::Colour textSecondary { 0xFF838893 };
    inline const juce::Colour textMuted     { 0xFF555963 };
    inline const juce::Colour dangerRed     { 0xFFFF4D5A };
}

class UltraLookAndFeel : public juce::LookAndFeel_V4 {
public:
    UltraLookAndFeel();

    juce::Font makeFont(float size, bool bold = false) const;

    void drawPopupMenuBackground(juce::Graphics& g, int width, int height) override;
    void drawPopupMenuItem(juce::Graphics& g, const juce::Rectangle<int>& area,
                           bool isSeparator, bool isActive, bool isHighlighted,
                           bool isTicked, bool hasSubMenu,
                           const juce::String& text, const juce::String& shortcutKeyText,
                           const juce::Drawable* icon, const juce::Colour* textColour) override;
    void drawScrollbar(juce::Graphics& g, juce::ScrollBar& scrollbar, int x, int y, int width, int height,
                       bool isScrollbarVertical, int thumbStartPosition, int thumbSize,
                       bool isMouseOver, bool isMouseDown) override;
    void drawCornerResizer(juce::Graphics& g, int w, int h, bool isMouseOver, bool isMouseDragging) override;
    static void drawChevronDown(juce::Graphics& g, juce::Rectangle<float> r, juce::Colour col);

    // Helper: draw the glowing futuristic wide ULTRACOMB vector wordmark
    static void drawUltraCombLogo(juce::Graphics& g, juce::Rectangle<float> bounds);

    // Helper: draw sleek vector icons matching docs screenshots
    static void drawPowerIcon(juce::Graphics& g, juce::Rectangle<float> r, juce::Colour col);
    static void drawGearIcon(juce::Graphics& g, juce::Rectangle<float> r, juce::Colour col);
    static void drawDiceIcon(juce::Graphics& g, juce::Rectangle<float> r, juce::Colour col);
    static void drawLockIcon(juce::Graphics& g, juce::Rectangle<float> r, bool locked, juce::Colour col);
    static void drawEmblemIcons(juce::Graphics& g, juce::Rectangle<float> r, juce::Colour col);
    static void drawRateModeIcon(juce::Graphics& g, juce::Rectangle<float> r, int modeIdx, juce::Colour col);
    static void drawTrigModeIcon(juce::Graphics& g, juce::Rectangle<float> r, int trigIdx, juce::Colour col);
    static void drawDotGrip(juce::Graphics& g, juce::Rectangle<float> r, int cols, int rows, juce::Colour col);
    static void drawEqShapeIcon(juce::Graphics& g, juce::Rectangle<float> r, int shapeType, bool isHighBand, juce::Colour col);
};

} // namespace ultracomb
