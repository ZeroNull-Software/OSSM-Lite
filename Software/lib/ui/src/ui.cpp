#include "ui.h"

#include <cctype>
#include <cstdio>
#include <cstring>
#include <string>

#include "SplashLayout.h"

extern "C" {
#include "qrcode.h"
}

namespace ui {

    void clearPage(u8g2_t* u8g2, bool includeFooter, bool includeHeader) {
        int y1 = includeHeader ? 0 : HEADER_HEIGHT;
        int y2 = includeFooter ? SCREEN_HEIGHT : PAGE_BOTTOM;
        u8g2_SetClipWindow(u8g2, 0, y1, SCREEN_WIDTH, y2);
        u8g2_ClearBuffer(u8g2);
    }

    void clearHeader(u8g2_t* u8g2) {
        u8g2_SetClipWindow(u8g2, 0, 0, ICON_AREA_X, HEADER_HEIGHT);
        u8g2_ClearBuffer(u8g2);
    }

    void clearFooter(u8g2_t* u8g2) {
        u8g2_SetClipWindow(u8g2, 0, SCREEN_HEIGHT, SCREEN_WIDTH, SCREEN_HEIGHT);
        u8g2_ClearBuffer(u8g2);
    }

    void clearIcons(u8g2_t* u8g2) {
        u8g2_SetClipWindow(u8g2, ICON_AREA_X, 0, SCREEN_WIDTH, HEADER_HEIGHT);
        u8g2_ClearBuffer(u8g2);
    }

    void setHeader(u8g2_t* u8g2, const char* text) {
        clearHeader(u8g2);
        u8g2_SetFont(u8g2, Font::header);
        u8g2_DrawStr(u8g2, 0, HEADER_HEIGHT, text);
        u8g2_SetMaxClipWindow(u8g2);
    }

    void setFooter(u8g2_t* u8g2, const char* left, const char* right) {
        std::string leftUpper(left);
        std::string rightUpper(right);
        for (auto& c : leftUpper) c = toupper(c);
        for (auto& c : rightUpper) c = toupper(c);
        clearFooter(u8g2);
        u8g2_SetFont(u8g2, Font::header);
        u8g2_DrawStr(u8g2, 0, SCREEN_HEIGHT, leftUpper.c_str());
        u8g2_DrawStr(
            u8g2, SCREEN_WIDTH - u8g2_GetStrWidth(u8g2, rightUpper.c_str()) - 8,
            SCREEN_HEIGHT, rightUpper.c_str());
        u8g2_SetMaxClipWindow(u8g2);
    }

    int drawWrappedText(u8g2_t* u8g2, int x, int y, const char* text,
                        bool center, int maxWidth) {
        if (maxWidth <= 0) maxWidth = u8g2_GetDisplayWidth(u8g2) - x;
        int lineHeight = u8g2_GetAscent(u8g2) + 2;
        int fontHeight = u8g2_GetAscent(u8g2);
        int cursorY = y + fontHeight;
        int lineCount = 0;

        std::string word;
        std::string line;
        size_t textLen = strlen(text);

        auto drawLine = [&](const std::string& l) {
            int drawX = x;
            if (center) {
                int lineWidth = u8g2_GetStrWidth(u8g2, l.c_str());
                drawX = (u8g2_GetDisplayWidth(u8g2) - x - lineWidth) / 2 + x;
            }
            u8g2_DrawStr(u8g2, drawX, cursorY, l.c_str());
            cursorY += lineHeight;
            lineCount++;
        };

        for (size_t i = 0; i < textLen; ++i) {
            if (text[i] == '\\' && i + 1 < textLen && text[i + 1] == 'n') {
                if (!word.empty()) {
                    if (!line.empty()) line += ' ';
                    line += word;
                }
                drawLine(line);
                line.clear();
                word.clear();
                i++;
                continue;
            }
            char c = text[i];
            if (c == ' ' || c == '\n' || i == textLen - 1) {
                if (i == textLen - 1 && c != ' ' && c != '\n') {
                    word += c;
                }
                std::string testLine = line;
                if (!testLine.empty()) testLine += ' ';
                testLine += word;
                int testWidth = u8g2_GetStrWidth(u8g2, testLine.c_str());
                if (testWidth > maxWidth && !line.empty()) {
                    drawLine(line);
                    line = word;
                } else {
                    if (!line.empty()) line += ' ';
                    line += word;
                }
                word.clear();
                if (c == '\n') {
                    drawLine(line);
                    line.clear();
                }
            } else {
                word += c;
            }
        }
        if (!line.empty()) {
            drawLine(line);
        }
        return lineCount;
    }

    // --- Page Render Functions ---

    void drawTextPage(u8g2_t* u8g2, const TextPage& page) {
        clearPage(u8g2, true, true);
        u8g2_SetMaxClipWindow(u8g2);

        int qrPixelWidth = 0;
        if (page.qrUrl) {
            QRCode qrcode;
            uint8_t qrcodeData[qrcode_getBufferSize(page.qrVersion)];
            qrcode_initText(&qrcode, qrcodeData, page.qrVersion, 0, page.qrUrl);
            int qrSize = qrcode.size * page.qrScale;
            int xOffset = SCREEN_WIDTH - qrSize;
            int yOffset = SCREEN_HEIGHT - qrSize;
            if (xOffset < 0) xOffset = 0;
            if (yOffset < 0) yOffset = 0;
            drawQR(u8g2, page.qrUrl, xOffset, yOffset, page.qrVersion,
                   page.qrScale);
            qrPixelWidth = qrSize;
        }

        int textW =
            qrPixelWidth > 0 ? SCREEN_WIDTH - qrPixelWidth - 4 : SCREEN_WIDTH;
        int y = 0;

        if (page.title) {
            u8g2_SetFont(u8g2, Font::bold);
            int ascent = u8g2_GetAscent(u8g2);
            u8g2_DrawUTF8(u8g2, 0, y + ascent, page.title);
            y += ascent + 2;
            int separatorW = qrPixelWidth > 0 ? textW : 80;
            u8g2_DrawHLine(u8g2, 0, y, separatorW);
            y += 2;
        }

        if (page.subtitle) {
            u8g2_SetFont(u8g2, Font::medium);
            int subW = u8g2_GetUTF8Width(u8g2, page.subtitle);
            if (subW <= textW) {
                int ascent = u8g2_GetAscent(u8g2);
                u8g2_DrawUTF8(u8g2, 0, y + ascent, page.subtitle);
                y += ascent + 2;
            } else {
                u8g2_SetFont(u8g2, Font::bold);
                subW = u8g2_GetUTF8Width(u8g2, page.subtitle);
                int ascent = u8g2_GetAscent(u8g2);
                if (subW <= textW) {
                    u8g2_DrawUTF8(u8g2, 0, y + ascent, page.subtitle);
                    y += ascent + 2;
                } else {
                    int len = strlen(page.subtitle);
                    int half = len / 2;
                    char firstHalf[32] = {0};
                    strncpy(firstHalf, page.subtitle, half);
                    u8g2_DrawUTF8(u8g2, 0, y + ascent, firstHalf);
                    y += ascent + 2;
                    u8g2_DrawUTF8(u8g2, 0, y + ascent, page.subtitle + half);
                    y += ascent + 2;
                }
            }
        }

        if (page.body) {
            if (y > 0) {
                u8g2_SetFont(u8g2, Font::base);
                drawWrappedText(u8g2, 0, y, page.body, false, textW);
            } else {
                drawStr::title(u8g2, page.body);
            }
        }

        if (page.bottomText) {
            u8g2_SetFont(u8g2, Font::base);
            u8g2_DrawUTF8(u8g2, 0, 62, page.bottomText);
        }

        if (page.scrollPercent >= 0) {
            drawShape::scroll(u8g2, page.scrollPercent);
        }
    }

    /**
     * The 'x' of the splash title: a plain X made of two straight
     * diagonal strokes, the low-DPI take on the docs logo mark (the SVG
     * path "M3 3 97 97M97 3 3 97" in docs/index.html). No outline, no
     * hollow center. Each scanline draws a short horizontal run of
     * Splash::X_STROKE pixels on each diagonal, clamped so the stroke
     * ends stay inside the size x size box (butt-cap ends, like the
     * SVG). Even-width strokes lean toward the vertical center so the
     * mark stays mirror-symmetric on both axes. Drawn with the current
     * draw color.
     */
    static void drawCollabMark(u8g2_t* u8g2, int x, int y, int size) {
        const int t = Splash::X_STROKE;
        for (int row = 0; row < size; row++) {
            int bias = (2 * row < size) ? (t - 1) / 2 : t / 2;
            // Top-left -> bottom-right diagonal and its mirror image.
            int starts[2] = {row - bias, size - t - row + bias};
            for (int start : starts) {
                if (start < 0) start = 0;
                if (start > size - t) start = size - t;
                u8g2_DrawHLine(u8g2, x + start, y + row, t);
            }
        }
    }

    /**
     * Draw the static branding banner, mirroring the docs logo
     * (docs/index.html banner): "CYBORGTOP" and "OSSM" sit either side
     * of a plain thin X - cap-height sized and resting on the title
     * baseline, just like the docs' baseline-aligned 0.72em SVG cross -
     * over a full-width underline, with the firmware version at the
     * bottom left and the zeronull.io branding at the bottom right.
     *
     * Fully static - no animation, wipes or typewriter effects - so it
     * is drawn once and simply held on screen. Kept as a standalone
     * helper so any state that wants the branding (splash, homing, ...)
     * can reuse it. Everything is procedural (lines only), so it adds
     * no bitmap assets and no fonts beyond the ones already linked in.
     */
    void drawSplashBanner(u8g2_t* u8g2, const char* version, const char* centerText) {
        using namespace Splash;

        clearPage(u8g2, true, true);
        u8g2_SetMaxClipWindow(u8g2);

        // --- title: two words around the plain collab X ---
        u8g2_SetFont(u8g2, Font::bold);
        int titleAscent = u8g2_GetAscent(u8g2);
        // Cap-height sized mark (docs: 0.72em), derived from the title
        // font so it tracks any future font change. ascent_A is the
        // capital 'A' height (u8g2_GetFontCapitalAHeight is not exported
        // in u8g2.h, but font_info is public, like u8g2_GetMaxCharHeight).
        int markSize = u8g2->font_info.ascent_A;
        int leftW = u8g2_GetUTF8Width(u8g2, strings::splashTitleLeft);
        int rightW = u8g2_GetUTF8Width(u8g2, strings::splashTitleRight);
        int titleW = leftW + X_GAP + markSize + X_GAP + rightW;
        int titleX = (SCREEN_WIDTH - titleW) / 2;
        if (titleX < 0) titleX = 0;
        int titleBaseline = TITLE_TOP + titleAscent;

        int markX = titleX + leftW + X_GAP;
        // Baseline-aligned (docs: vertical-align: baseline): the mark's
        // bottom row matches the letters' bottom row, its top reaches
        // the cap height - no overshoot.
        int markY = titleBaseline - markSize;

        u8g2_DrawUTF8(u8g2, titleX, titleBaseline, strings::splashTitleLeft);
        u8g2_DrawUTF8(u8g2, markX + markSize + X_GAP, titleBaseline,
                      strings::splashTitleRight);
        drawCollabMark(u8g2, markX, markY, markSize);

        // --- static underline spanning the full title ---
        u8g2_DrawHLine(u8g2, titleX, titleBaseline + 4, titleW);

        // --- version bottom left, zeronull.io bottom right, both static ---
        u8g2_SetFont(u8g2, Font::header);
        if (version) {
            char buf[24];
            snprintf(buf, sizeof(buf), "v%s", version);
            u8g2_DrawUTF8(u8g2, 2, SCREEN_HEIGHT - 2, buf);
        }

        // --- optional centered status line (e.g., homing) ---
        if (centerText) {
            drawStr::centered(u8g2, SCREEN_HEIGHT / 2 + 4, centerText);
        }
        int urlW = u8g2_GetUTF8Width(u8g2, strings::splashUrl);
        u8g2_DrawUTF8(u8g2, SCREEN_WIDTH - 2 - urlW, SCREEN_HEIGHT - 2,
                      strings::splashUrl);
    }

    void drawLogo(u8g2_t* u8g2, const LogoData& data) {
        clearPage(u8g2, true, true);
        u8g2_SetMaxClipWindow(u8g2);
        drawStr::title(u8g2, data.title);
        u8g2_DrawXBMP(u8g2, data.x, data.y, data.w, data.h, data.bitmap);
        if (data.version) {
            u8g2_SetFont(u8g2, Font::small);
            u8g2_DrawUTF8(u8g2, 1, SCREEN_HEIGHT - 1, data.version);
        }
    }

    void drawPreflight(u8g2_t* u8g2, const PreflightData& data) {
        clearPage(u8g2, true, true);
        u8g2_SetMaxClipWindow(u8g2);
        drawStr::title(u8g2, data.title);

        char speedStr[32];
        snprintf(speedStr, sizeof(speedStr), "%s: %d%%", data.speedLabel,
                 (int)data.speedPercentage);
        drawStr::centered(u8g2, 25, speedStr);
        drawStr::multiLine(u8g2, 0, 40, data.warning);
    }

    void drawPlayControls(u8g2_t* u8g2, const PlayControlsData& data) {
        clearPage(u8g2, true);
        u8g2_SetMaxClipWindow(u8g2);

        if (data.headerText) {
            setHeader(u8g2, data.headerText);
        }

        u8g2_SetFont(u8g2, Font::base);

        if (!data.isStreaming) {
            drawShape::settingBar(
                u8g2, data.speedLabel ? data.speedLabel : strings::speed,
                data.speed);
        } else {
            drawShape::settingBar(u8g2, strings::max, data.speed);
            u8g2_SetFont(u8g2, Font::bold);
            u8g2_DrawUTF8(u8g2, 14, 36,
                          data.speedLabel ? data.speedLabel : strings::speed);
        }

        const char* minLabel =
            data.minLabel ? data.minLabel : strings::min;

        if (data.isStrokeEngine) {
            if (data.activeControl == PlayControls::SENSATION) {
                drawShape::settingBar(u8g2, strings::sensation, data.sensation,
                                      128, 0, RIGHT_ALIGNED, 7);
                drawShape::rangeBarSmall(u8g2, data.minPosition, data.maxPosition, 113);
            } else {
                bool maxActive = (data.activeControl == PlayControls::MAX_POSITION);
                const char* rangeLabel = maxActive ? strings::max : minLabel;
                drawShape::settingBarSmall(u8g2, data.sensation, 125);
                drawShape::rangeBar(u8g2, rangeLabel, data.minPosition,
                                    data.maxPosition, maxActive, 123, 0,
                                    RIGHT_ALIGNED);
            }
        } else if (data.isStreaming) {
            switch (data.activeControl) {
                case PlayControls::BUFFER:
                    drawShape::settingBar(u8g2, strings::buffer, data.buffer,
                                          128, 0, RIGHT_ALIGNED, 15);
                    drawShape::settingBarSmall(u8g2, data.sensation, 113);
                drawShape::rangeBarSmall(u8g2, data.minPosition, data.maxPosition, 108);
                    break;
                case PlayControls::MIN_POSITION:
                    drawShape::settingBarSmall(u8g2, data.buffer, 125);
                    drawShape::settingBarSmall(u8g2, data.sensation, 120);
                    drawShape::rangeBar(u8g2, strings::min, data.minPosition,
                                    data.maxPosition, false, 118, 0,
                                    RIGHT_ALIGNED);
                    break;
                case PlayControls::SENSATION: {
                    drawShape::settingBarSmall(u8g2, data.buffer, 125);
                    drawShape::settingBar(u8g2, strings::max, data.sensation,
                                          123, 0, RIGHT_ALIGNED, 10);
                    u8g2_SetFont(u8g2, Font::bold);
                    const char* accelLabel = strings::accel;
                    int sw = u8g2_GetUTF8Width(u8g2, accelLabel);
                    u8g2_DrawUTF8(u8g2, 99 - sw, 36, accelLabel);
                    drawShape::rangeBarSmall(u8g2, data.minPosition, data.maxPosition, 108);
                    break;
                }
                case PlayControls::MAX_POSITION:
                    drawShape::settingBarSmall(u8g2, data.buffer, 125);
                    drawShape::settingBarSmall(u8g2, data.sensation, 120);
                    drawShape::rangeBar(u8g2, strings::max, data.minPosition, data.maxPosition, true, 118, 0, RIGHT_ALIGNED);
                    break;
            }
        } else {
            drawShape::settingBar(u8g2, strings::depth, data.maxPosition, 118, 0,
                                  RIGHT_ALIGNED);
        }

        short lh3 = 56;
        short lh4 = 64;

        if (!data.isStreaming) {
            u8g2_SetFont(u8g2, Font::small);
            char countStr[16];
            snprintf(countStr, sizeof(countStr), "# %d", data.strokeCount);
            u8g2_DrawUTF8(u8g2, 14, lh4, countStr);
        }

        if (data.isStreaming && data.distanceStr) {
            int sw = u8g2_GetUTF8Width(u8g2, data.distanceStr);
            u8g2_DrawUTF8(u8g2, 104 - sw, lh3, data.distanceStr);
        }

        if (!data.isStreaming && data.timeStr) {
            int sw = u8g2_GetUTF8Width(u8g2, data.timeStr);
            u8g2_DrawUTF8(u8g2, 104 - sw, lh4, data.timeStr);
        }
    }

    void drawMenu(u8g2_t* u8g2, const MenuData& data) {
        clearPage(u8g2, true, false);
        u8g2_SetMaxClipWindow(u8g2);

        if (data.numItems <= 0 || !data.items) return;

        int leftPadding = 6;
        int fontSize = 8;
        int itemHeight = 20;
        int idx = data.selectedIndex;
        int n = data.numItems;

        drawShape::scroll(u8g2, scrollPercent(idx, n));

        int textClipRight = 120;
        u8g2_SetClipWindow(u8g2, 0, 0, textClipRight, SCREEN_HEIGHT);

        u8g2_SetFont(u8g2, Font::base);
        // Render-only boundary indication: the selected item stays centered,
        // but the row above is left blank on the first item and the row below
        // on the last item. Scrolling itself still wraps (encoder behaviour).
        if (idx > 0) {
            u8g2_DrawUTF8(u8g2, leftPadding, itemHeight * 1,
                          data.items[idx - 1]);
        }
        if (idx < n - 1) {
            u8g2_DrawUTF8(u8g2, leftPadding, itemHeight * 3,
                          data.items[idx + 1]);
        }

        u8g2_SetFont(u8g2, Font::bold);
        u8g2_DrawUTF8(u8g2, leftPadding, itemHeight * 2, data.items[idx]);

        u8g2_SetMaxClipWindow(u8g2);

        int visibleItems = 3;
        u8g2_DrawRFrame(
            u8g2, 0,
            itemHeight * (visibleItems / 2) - (fontSize - itemHeight) / 2, 120,
            itemHeight, 2);

        u8g2_DrawLine(u8g2, 2, 2 + fontSize / 2 + 2 * itemHeight, 119,
                      2 + fontSize / 2 + 2 * itemHeight);
        u8g2_DrawLine(u8g2, 120, 4 + fontSize / 2 + itemHeight, 120,
                      1 + fontSize / 2 + 2 * itemHeight);

        u8g2_SetMaxClipWindow(u8g2);
    }

    void drawQR(u8g2_t* u8g2, const char* text, int originX, int originY,
                uint8_t version, int scale) {
        QRCode qrcode;
        uint8_t qrcodeData[qrcode_getBufferSize(version)];
        qrcode_initText(&qrcode, qrcodeData, version, 0, text);

        for (uint8_t y = 0; y < qrcode.size; y++) {
            for (uint8_t x = 0; x < qrcode.size; x++) {
                if (qrcode_getModule(&qrcode, x, y)) {
                    if (scale == 1) {
                        u8g2_DrawPixel(u8g2, originX + x, originY + y);
                    } else {
                        u8g2_DrawBox(u8g2, originX + x * scale,
                                     originY + y * scale, scale, scale);
                    }
                }
            }
        }
    }

    void drawHeaderIcons(u8g2_t* u8g2, const HeaderIconsData& data) {
        clearIcons(u8g2);
        u8g2_SetMaxClipWindow(u8g2);
        u8g2_SetFont(u8g2, Font::icons);

        switch (data.wifi) {
            case WifiStatus::DISCONNECTED:
                // No icon while WiFi is disconnected: clearIcons above
                // already blanked the area, so just leave it empty.
                break;
            case WifiStatus::CONNECTING:
                u8g2_DrawGlyph(u8g2, WIFI_ICON_X, ICON_Y,
                               IconGlyph::WIFI_CONNECTING);
                break;
            case WifiStatus::CONNECTED:
                u8g2_DrawGlyph(u8g2, WIFI_ICON_X, ICON_Y,
                               IconGlyph::WIFI_CONNECTED);
                break;
            case WifiStatus::ERROR: {
                u8g2_DrawGlyph(u8g2, WIFI_ICON_X, ICON_Y, IconGlyph::WIFI_OFF);
                constexpr int ex = WIFI_ICON_X + 11;
                u8g2_DrawPixel(u8g2, ex, ICON_Y - 5);
                u8g2_DrawPixel(u8g2, ex, ICON_Y - 4);
                u8g2_DrawPixel(u8g2, ex, ICON_Y - 3);
                u8g2_DrawPixel(u8g2, ex, ICON_Y - 1);
                break;
            }
        }

        constexpr int BLE_SUB_X = BLE_ICON_X - 3;
        constexpr int BLE_IND_X = BLE_SUB_X + 7;

        constexpr int BLE_Y = ICON_Y - 1;
        constexpr int BLE_SUB_Y = ICON_Y - 1;

        // When BLE is disabled the caller hides the icon entirely (see
        // drawBleIcon in HeaderBar.cpp); the circle below is only the
        // enabled-but-not-connected indicator.
        switch (data.ble) {
            case BleStatus::CONNECTED:
                u8g2_DrawGlyph(u8g2, BLE_ICON_X, BLE_Y,
                               IconGlyph::BLE_SMALL);
                break;
            case BleStatus::DISCONNECTED: {
                constexpr int cx = BLE_ICON_X + 4;
                constexpr int cy = ICON_Y - 5;
                u8g2_DrawCircle(u8g2, cx, cy, 3, U8G2_DRAW_ALL);
                break;
            }
            case BleStatus::CONNECTING:
            case BleStatus::ADVERTISING:
                u8g2_DrawGlyph(u8g2, BLE_SUB_X, BLE_Y, IconGlyph::BLE_SMALL);
                u8g2_DrawPixel(u8g2, BLE_IND_X, BLE_SUB_Y);
                u8g2_DrawPixel(u8g2, BLE_IND_X + 2, BLE_SUB_Y);
                u8g2_DrawPixel(u8g2, BLE_IND_X + 4, BLE_SUB_Y);
                break;
            case BleStatus::ERROR: {
                u8g2_DrawGlyph(u8g2, BLE_SUB_X, BLE_Y, IconGlyph::BLE_SMALL);
                constexpr int ex = BLE_ICON_X + 7;
                u8g2_DrawPixel(u8g2, ex, ICON_Y - 7);
                u8g2_DrawPixel(u8g2, ex, ICON_Y - 6);
                u8g2_DrawPixel(u8g2, ex, ICON_Y - 5);
                u8g2_DrawPixel(u8g2, ex, ICON_Y - 3);
                break;
            }
        }
    }

}  // namespace ui
