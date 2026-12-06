#ifndef UI_SPLASH_LAYOUT_H
#define UI_SPLASH_LAYOUT_H

namespace ui {
namespace Splash {

    // Layout constants for the static branding banner ("CYBORGTOP x OSSM"
    // title with underline, version + zeronull.io footer) drawn by
    // ui::drawSplashBanner.
    // The banner is fully static - no animation - and everything is
    // procedural (no bitmaps and no extra fonts), so it costs a little
    // code space and nothing beyond the existing display buffer.

    // Title layout
    constexpr int TITLE_TOP = 8;

    // Collab mark between the two title words, mirroring the docs logo
    // (docs/index.html banner): a plain thin X - two straight diagonal
    // strokes, like the SVG path "M3 3 97 97M97 3 3 97" - with no
    // outline or hollow center. It is sized to the title font's capital
    // height at draw time (the docs use 0.72em, i.e. cap height) and
    // sits on the title baseline (the docs use vertical-align:
    // baseline), kept X_GAP pixels clear of each word. X_STROKE is the
    // diagonal thickness in pixels: the docs stroke is ~11% of cap
    // height, which rounds to a single pixel at this DPI, keeping the
    // mark lighter than the bold title words.
    constexpr int X_GAP = 3;
    constexpr int X_STROKE = 1;

}  // namespace Splash
}  // namespace ui

#endif  // UI_SPLASH_LAYOUT_H