#ifndef UI_SPLASH_LAYOUT_H
#define UI_SPLASH_LAYOUT_H

namespace ui {
namespace Splash {

    // Layout constants for the static branding banner ("CYBORGTOP x OSSM"
    // title with underline, version + zeronull.io footer) drawn by
    // ui::drawSplashBanner. The banner is fully static - no animation -
    // and everything is procedural (no bitmaps and no extra fonts), so
    // it costs a little code space and nothing beyond the existing
    // display buffer.

    // Title layout
    constexpr int TITLE_TOP = 8;

    // Stylized collab mark between the two title words: an outlined 'X'
    // with a small filled x floating in its hollow center (a low-DPI
    // take on the collaboration mark). X_MARK_SIZE pixels square, kept
    // X_GAP pixels clear of each word, its top row X_MARK_TOP pixels
    // above the title baseline so it overshoots the cap height like a
    // logo mark.
    constexpr int X_MARK_SIZE = 11;
    constexpr int X_GAP = 3;
    constexpr int X_MARK_TOP = 9;

}  // namespace Splash
}  // namespace ui

#endif  // UI_SPLASH_LAYOUT_H