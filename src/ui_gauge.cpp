#include "ui_gauge.h"
#include "config.h"
#include <math.h>

namespace {
    constexpr uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
        return static_cast<uint16_t>(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
    }

    // AMOLED-optimized palette (true black background blends seamlessly into bezel)
    constexpr uint16_t COL_BG          = rgb565(0, 0, 0);
    constexpr uint16_t COL_SURFACE     = rgb565(13, 18, 25);
    constexpr uint16_t COL_PANEL       = rgb565(18, 25, 35);
    constexpr uint16_t COL_TRACK       = rgb565(28, 38, 52);
    constexpr uint16_t COL_BORDER      = rgb565(38, 52, 70);
    constexpr uint16_t COL_TICK        = rgb565(34, 46, 62);
    constexpr uint16_t COL_GLASS       = rgb565(30, 44, 62);
    constexpr uint16_t COL_STEEL       = rgb565(76, 90, 108);

    constexpr uint16_t COL_FORD_BLUE   = rgb565(34, 152, 255);
    constexpr uint16_t COL_BLUE_GLOW   = rgb565(16, 66, 118);

    constexpr uint16_t COL_TEXT_PRI    = rgb565(245, 248, 252);
    constexpr uint16_t COL_TEXT_SEC    = rgb565(168, 180, 196);
    constexpr uint16_t COL_TEXT_DIM    = rgb565(104, 118, 136);

    constexpr uint16_t COL_OK_GREEN    = rgb565(46, 230, 122);
    constexpr uint16_t COL_WARN_AMBER  = rgb565(255, 178, 36);
    constexpr uint16_t COL_CRIT_RED    = rgb565(255, 62, 82);

    constexpr uint16_t COL_TINT_AMBER  = rgb565(46, 32, 8);
    constexpr uint16_t COL_TINT_RED    = rgb565(54, 14, 20);
    constexpr uint16_t COL_TINT_GREEN  = rgb565(10, 44, 24);
    constexpr uint16_t COL_DRL_WHITE   = rgb565(210, 232, 255);
    constexpr uint16_t COL_TAIL_RED    = rgb565(215, 36, 48);

    float clamp01(float v) {
        if (v < 0.0f) return 0.0f;
        if (v > 1.0f) return 1.0f;
        return v;
    }
}

bool RoundGaugeUI::begin() {
    if (!_tft.init()) {
        Serial.println("ERROR: CO5300 AMOLED initialization failed.");
        return false;
    }
    _tft.setRotation(0);
    _tft.setBrightness(220);
    _tft.fillScreen(TFT_BLACK);

    // Allocate the native 466x466 16-bit frame sprite directly in 8MB OPI PSRAM
    _canvas.setPsram(true);
    _canvas.setColorDepth(16);
    if (_canvas.createSprite(PANEL_SIZE, PANEL_SIZE) == nullptr) {
        Serial.println("ERROR: Could not allocate 466x466 AMOLED sprite in PSRAM.");
        return false;
    }
    _canvas.fillSprite(COL_BG);
    return true;
}

void RoundGaugeUI::nextPage() {
    uint8_t next = (static_cast<uint8_t>(_page) + 1) % static_cast<uint8_t>(GaugePage::PAGE_COUNT);
    _page = static_cast<GaugePage>(next);
}

void RoundGaugeUI::render(const VgateObdBle& obd) {
    const FlexVehicleData data = obd.getData();

    // drawOuterBezel renders the anti-aliased ring and clears the circular interior to COL_BG
    drawOuterBezel(data);

    switch (_page) {
        case GaugePage::DEBUG_LOG:
            renderDebugLogPage(obd);
            break;
        case GaugePage::ALL_IN_ONE:
            renderAllInOnePage(data);
            break;
        case GaugePage::TPMS_LARGE:
            renderTpmsLargePage(data);
            break;
        case GaugePage::TEMPS_LARGE:
            renderTempsLargePage(data);
            break;
        default:
            renderAllInOnePage(data);
            break;
    }

    drawStatusPill(data);
    drawPageDots();

    _canvas.pushSprite(&_tft, 0, 0);
}

bool RoundGaugeUI::hasCriticalAlert(const FlexVehicleData& data) const {
    auto tireCrit = [](float psi) {
        return psi >= 0.0f && (psi <= TIRE_PSI_LOW_CRIT || psi >= TIRE_PSI_HIGH_CRIT);
    };
    if (tireCrit(data.tireLF) || tireCrit(data.tireRF) || tireCrit(data.tireLR) || tireCrit(data.tireRR)) {
        return true;
    }
    if (data.transTempF > -100.0f && data.transTempF >= TRANS_TEMP_CRIT_F) return true;
    if (data.coolantTempF > -100.0f && data.coolantTempF >= COOLANT_TEMP_CRIT_F) return true;
    if (data.batteryVolt > 0.0f && data.batteryVolt <= BATT_VOLT_LOW_CRIT) return true;
    return false;
}

bool RoundGaugeUI::hasWarningAlert(const FlexVehicleData& data) const {
    auto tireWarn = [](float psi) {
        return psi >= 0.0f && (psi <= TIRE_PSI_LOW_WARN || psi >= TIRE_PSI_HIGH_WARN);
    };
    if (tireWarn(data.tireLF) || tireWarn(data.tireRF) || tireWarn(data.tireLR) || tireWarn(data.tireRR)) {
        return true;
    }
    if (data.transTempF > -100.0f && data.transTempF >= TRANS_TEMP_WARN_F) return true;
    if (data.coolantTempF > -100.0f && data.coolantTempF >= COOLANT_TEMP_WARN_F) return true;
    if (data.batteryVolt > 0.0f && data.batteryVolt <= BATT_VOLT_LOW_WARN) return true;
    return false;
}

void RoundGaugeUI::drawOuterBezel(const FlexVehicleData& data) {
    uint16_t ringColor = COL_FORD_BLUE;
    if (hasCriticalAlert(data)) {
        ringColor = COL_CRIT_RED;
    } else if (hasWarningAlert(data)) {
        ringColor = COL_WARN_AMBER;
    } else if (data.state == ObdState::DEMO_MODE) {
        ringColor = COL_WARN_AMBER;
    } else if (data.state != ObdState::READY) {
        ringColor = COL_STEEL;
    }

    // Crisp anti-aliased 4px outer status ring + clean interior black fill
    _canvas.fillSmoothCircle(CENTER_X, CENTER_Y, 231, ringColor);
    _canvas.fillSmoothCircle(CENTER_X, CENTER_Y, 227, COL_BG);

    // Subtle precision hairline ring & 12 clock ticks
    _canvas.drawCircle(CENTER_X, CENTER_Y, 220, COL_BORDER);
    for (int i = 0; i < 12; ++i) {
        const float rad = (i * 30.0f) * (3.14159265f / 180.0f);
        const float cosA = cosf(rad);
        const float sinA = sinf(rad);
        const bool cardinal = (i % 3 == 0);
        const float rInner = cardinal ? 215.0f : 217.0f;
        const float rOuter = 224.0f;
        const int x0 = CENTER_X + static_cast<int>(roundf(cosA * rInner));
        const int y0 = CENTER_Y + static_cast<int>(roundf(sinA * rInner));
        const int x1 = CENTER_X + static_cast<int>(roundf(cosA * rOuter));
        const int y1 = CENTER_Y + static_cast<int>(roundf(sinA * rOuter));
        _canvas.drawLine(x0, y0, x1, y1, cardinal ? COL_STEEL : COL_TICK);
    }
}

void RoundGaugeUI::drawStatusPill(const FlexVehicleData& data) {
    const int pillW = 214;
    const int pillH = 28;
    const int pillX = CENTER_X - pillW / 2;
    const int pillY = 394;

    uint16_t dotCol  = COL_WARN_AMBER;
    uint16_t haloCol = COL_TINT_AMBER;
    if (data.state == ObdState::READY) {
        dotCol  = COL_OK_GREEN;
        haloCol = COL_TINT_GREEN;
    } else if (data.state == ObdState::DEMO_MODE) {
        dotCol  = COL_FORD_BLUE;
        haloCol = COL_BLUE_GLOW;
    }

    _canvas.fillSmoothRoundRect(pillX, pillY, pillW, pillH, 14, COL_PANEL);
    _canvas.drawRoundRect(pillX, pillY, pillW, pillH, 14, COL_BORDER);

    // Anti-aliased indicator dot with soft halo
    const int dotX = pillX + 18;
    const int dotY = pillY + pillH / 2;
    _canvas.fillSmoothCircle(dotX, dotY, 7, haloCol);
    _canvas.fillSmoothCircle(dotX, dotY, 4, dotCol);

    _canvas.setFont(&fonts::FreeSansBold9pt7b);
    _canvas.setTextDatum(middle_center);
    _canvas.setTextColor(COL_TEXT_SEC);
    _canvas.drawString(data.statusText, CENTER_X + 10, dotY + 1);
}

void RoundGaugeUI::drawPageDots() {
    const int count = static_cast<int>(GaugePage::PAGE_COUNT);
    const int activeIdx = static_cast<int>(_page);
    const int dotY = 435;
    const int spacing = 16;
    const int startX = CENTER_X - ((count - 1) * spacing) / 2;

    for (int i = 0; i < count; ++i) {
        const int x = startX + i * spacing;
        if (i == activeIdx) {
            _canvas.fillSmoothRoundRect(x - 6, dotY - 3, 13, 6, 3, COL_FORD_BLUE);
        } else {
            _canvas.fillSmoothCircle(x, dotY, 3, COL_BORDER);
        }
    }
}

void RoundGaugeUI::drawProgressBar(int x, int y, int w, int h, float value, float minVal, float maxVal,
                                   uint16_t fillCol, bool hasTargetTick, float targetVal) {
    const int r = h / 2;
    _canvas.fillSmoothRoundRect(x, y, w, h, r, COL_TRACK);

    if (value > -100.0f && maxVal > minVal) {
        const float ratio = clamp01((value - minVal) / (maxVal - minVal));
        int fillW = static_cast<int>(roundf(ratio * w));
        if (fillW < h && ratio > 0.0f) fillW = h;
        if (fillW > w) fillW = w;
        if (fillW > 0) {
            _canvas.fillSmoothRoundRect(x, y, fillW, h, r, fillCol);
        }
    }

    if (hasTargetTick && maxVal > minVal) {
        const float tRatio = clamp01((targetVal - minVal) / (maxVal - minVal));
        const int tx = x + static_cast<int>(roundf(tRatio * w));
        _canvas.fillRect(tx - 1, y - 2, 2, h + 4, COL_TEXT_PRI);
    }
}

void RoundGaugeUI::drawTempValue(int cx, int cy, float tempF, const lgfx::IFont* valFont,
                                 const lgfx::IFont* unitFont, uint16_t valCol, bool rightAlign) {
    char numBuf[12];
    if (tempF > -100.0f) {
        snprintf(numBuf, sizeof(numBuf), "%.0f", tempF);
    } else {
        snprintf(numBuf, sizeof(numBuf), "--");
    }

    _canvas.setFont(valFont);
    const int numW = _canvas.textWidth(numBuf);
    const int numH = _canvas.fontHeight();

    _canvas.setFont(unitFont);
    const int unitW = _canvas.textWidth("F");

    const int degR = (numH >= 48) ? 4 : 3;
    const int degGap = degR * 2 + 5;
    const int totalW = numW + degGap + unitW;

    const int x0 = rightAlign ? (cx - totalW) : (cx - totalW / 2);

    // Draw main number
    _canvas.setFont(valFont);
    _canvas.setTextDatum(middle_left);
    _canvas.setTextColor(valCol);
    _canvas.drawString(numBuf, x0, cy);

    // Draw crisp vector degree symbol
    const int degX = x0 + numW + degR + 2;
    const int degY = cy - (numH / 4) - 1;
    _canvas.drawCircle(degX, degY, degR, COL_TEXT_DIM);
    if (degR >= 4) {
        _canvas.drawCircle(degX, degY, degR - 1, COL_TEXT_DIM);
    }

    // Draw 'F' unit
    _canvas.setFont(unitFont);
    _canvas.setTextDatum(middle_left);
    _canvas.setTextColor(COL_TEXT_DIM);
    _canvas.drawString("F", x0 + numW + degGap, cy + 2);
}

void RoundGaugeUI::drawVoltValue(int cx, int cy, float volt, const char* fmt, const lgfx::IFont* valFont,
                                 const lgfx::IFont* unitFont, uint16_t valCol, bool rightAlign) {
    char numBuf[12];
    if (volt > 0.0f) {
        snprintf(numBuf, sizeof(numBuf), fmt, volt);
    } else {
        snprintf(numBuf, sizeof(numBuf), "--.-");
    }

    _canvas.setFont(valFont);
    const int numW = _canvas.textWidth(numBuf);

    _canvas.setFont(unitFont);
    const int unitW = _canvas.textWidth("V");

    const int gap = 4;
    const int totalW = numW + gap + unitW;
    const int x0 = rightAlign ? (cx - totalW) : (cx - totalW / 2);

    _canvas.setFont(valFont);
    _canvas.setTextDatum(middle_left);
    _canvas.setTextColor(valCol);
    _canvas.drawString(numBuf, x0, cy);

    _canvas.setFont(unitFont);
    _canvas.setTextDatum(middle_left);
    _canvas.setTextColor(COL_TEXT_DIM);
    _canvas.drawString("V", x0 + numW + gap, cy + 3);
}

void RoundGaugeUI::drawFlexCarIcon(int cx, int cy, const FlexVehicleData& data) {
    const int carW = 72;
    const int carH = 152;
    const int left = cx - carW / 2;
    const int top  = cy - carH / 2;

    const uint16_t cLF = getTireColor(data.tireLF);
    const uint16_t cRF = getTireColor(data.tireRF);
    const uint16_t cLR = getTireColor(data.tireLR);
    const uint16_t cRR = getTireColor(data.tireRR);

    // 4 Wheel indicators flanking wheel wells (front & rear axles)
    const int tireW = 11;
    const int tireH = 30;
    const int frontTireY = top + 20;
    const int rearTireY  = top + carH - 50;

    _canvas.fillSmoothRoundRect(left - tireW + 1, frontTireY, tireW, tireH, 4, cLF);
    _canvas.fillSmoothRoundRect(left + carW - 1,  frontTireY, tireW, tireH, 4, cRF);
    _canvas.fillSmoothRoundRect(left - tireW + 1, rearTireY,  tireW, tireH, 4, cLR);
    _canvas.fillSmoothRoundRect(left + carW - 1,  rearTireY,  tireW, tireH, 4, cRR);

    // Side mirrors
    _canvas.fillSmoothRoundRect(left - 7,        top + 43, 8, 11, 3, COL_STEEL);
    _canvas.fillSmoothRoundRect(left + carW - 1, top + 43, 8, 11, 3, COL_STEEL);

    // Main boxy Ford Flex body shell
    _canvas.fillSmoothRoundRect(left, top, carW, carH, 14, COL_PANEL);
    _canvas.drawRoundRect(left, top, carW, carH, 14, COL_FORD_BLUE);
    _canvas.drawRoundRect(left + 1, top + 1, carW - 2, carH - 2, 13, COL_BLUE_GLOW);

    // Front LED DRL / headlight accents & hood character lines
    _canvas.fillSmoothRoundRect(left + 9,  top + 2, 15, 3, 1, COL_DRL_WHITE);
    _canvas.fillSmoothRoundRect(left + carW - 24, top + 2, 15, 3, 1, COL_DRL_WHITE);
    _canvas.drawFastVLine(left + 16, top + 9, 16, COL_BORDER);
    _canvas.drawFastVLine(left + carW - 17, top + 9, 16, COL_BORDER);

    // Front panoramic windshield
    _canvas.fillSmoothRoundRect(left + 8, top + 28, carW - 16, 22, 6, COL_GLASS);
    _canvas.drawRoundRect(left + 8, top + 28, carW - 16, 22, 6, COL_STEEL);

    // Iconic Ford Flex grooved roof panel (5 longitudinal ribs)
    _canvas.fillSmoothRoundRect(left + 9, top + 55, carW - 18, 69, 5, COL_SURFACE);
    for (int i = 0; i < 5; ++i) {
        const int rx = left + 16 + i * 10;
        _canvas.drawFastVLine(rx, top + 60, 59, COL_BORDER);
    }

    // Rear liftgate glass
    _canvas.fillSmoothRoundRect(left + 10, top + carH - 22, carW - 20, 12, 4, COL_GLASS);
    _canvas.drawRoundRect(left + 10, top + carH - 22, carW - 20, 12, 4, COL_STEEL);

    // Rear ruby taillight accents
    _canvas.fillSmoothRoundRect(left + 10, top + carH - 5, 16, 3, 1, COL_TAIL_RED);
    _canvas.fillSmoothRoundRect(left + carW - 26, top + carH - 5, 16, 3, 1, COL_TAIL_RED);
}

void RoundGaugeUI::renderAllInOnePage(const FlexVehicleData& data) {
    char buf[16];

    // ---- Top Section: Engine Coolant & 6F50 Transmission Temp ----
    _canvas.drawFastVLine(CENTER_X, 50, 68, COL_BORDER);
    _canvas.drawFastHLine(68, 126, PANEL_SIZE - 136, COL_BORDER);

    _canvas.setFont(&fonts::FreeSansBold9pt7b);
    _canvas.setTextDatum(top_center);
    _canvas.setTextColor(COL_TEXT_SEC);
    _canvas.drawString("COOLANT", 158, 54);
    _canvas.drawString("TRANS", 308, 54);

    const uint16_t coolCol  = getCoolantColor(data.coolantTempF);
    const uint16_t transCol = getTransColor(data.transTempF);

    drawTempValue(158, 90, data.coolantTempF, &fonts::FreeSansBold18pt7b, &fonts::FreeSansBold9pt7b, coolCol);
    drawTempValue(308, 90, data.transTempF,   &fonts::FreeSansBold18pt7b, &fonts::FreeSansBold9pt7b, transCol);

    drawProgressBar(114, 112, 88, 4, data.coolantTempF, 120.0f, 240.0f, coolCol);
    drawProgressBar(264, 112, 88, 4, data.transTempF,   100.0f, 245.0f, transCol);

    // ---- Middle Section: Ford Flex Silhouette + 4 Corner Tire Cards ----
    drawFlexCarIcon(CENTER_X, 226, data);

    auto drawCornerCard = [&](int x, int y, const char* pos, float psi, bool isLeft) {
        constexpr int cardW = 132;
        constexpr int cardH = 76;
        const uint16_t statusCol = getTireColor(psi);
        const uint16_t tintCol   = getTireTint(psi);
        const bool isAlert       = (tintCol != COL_SURFACE);

        _canvas.fillSmoothRoundRect(x, y, cardW, cardH, 12, tintCol);
        _canvas.drawRoundRect(x, y, cardW, cardH, 12, isAlert ? statusCol : COL_BORDER);

        // Vertical status accent bar on the inner edge facing the tire
        const int barX = isLeft ? (x + cardW - 9) : (x + 5);
        _canvas.fillSmoothRoundRect(barX, y + 12, 4, cardH - 24, 2, statusCol);

        // Subtle connector line between card and tire
        const int connY = y + cardH / 2;
        if (isLeft) {
            _canvas.drawFastHLine(x + cardW, connY, 9, isAlert ? statusCol : COL_BORDER);
        } else {
            _canvas.drawFastHLine(x - 9, connY, 9, isAlert ? statusCol : COL_BORDER);
        }

        // Card header row: corner code + PSI unit
        const int innerLeft  = isLeft ? (x + 12) : (x + 16);
        const int innerRight = isLeft ? (x + cardW - 16) : (x + cardW - 12);

        _canvas.setFont(&fonts::FreeSansBold9pt7b);
        _canvas.setTextDatum(top_left);
        _canvas.setTextColor(COL_TEXT_SEC);
        _canvas.drawString(pos, innerLeft, y + 8);

        _canvas.setFont(&fonts::DejaVu12);
        _canvas.setTextDatum(top_right);
        _canvas.setTextColor(COL_TEXT_DIM);
        _canvas.drawString("PSI", innerRight, y + 10);

        // Large high-contrast tire PSI value
        _canvas.setFont(&fonts::FreeSansBold24pt7b);
        _canvas.setTextDatum(middle_center);
        _canvas.setTextColor(statusCol);
        if (psi >= 0.0f) snprintf(buf, sizeof(buf), "%.1f", psi);
        else snprintf(buf, sizeof(buf), "--.-");
        const int textCenterX = (innerLeft + innerRight) / 2;
        _canvas.drawString(buf, textCenterX, y + 51);
    };

    drawCornerCard(46,  144, "LF", data.tireLF, true);
    drawCornerCard(288, 144, "RF", data.tireRF, false);
    drawCornerCard(46,  232, "LR", data.tireLR, true);
    drawCornerCard(288, 232, "RR", data.tireRR, false);

    // ---- Bottom Section: Intake Air Temp & Battery Voltage ----
    _canvas.drawFastHLine(76, 324, PANEL_SIZE - 152, COL_BORDER);
    _canvas.drawFastVLine(CENTER_X, 332, 52, COL_BORDER);

    _canvas.setFont(&fonts::FreeSansBold9pt7b);
    _canvas.setTextDatum(top_center);
    _canvas.setTextColor(COL_TEXT_SEC);
    _canvas.drawString("INTAKE",  158, 332);
    _canvas.drawString("BATTERY", 308, 332);

    drawTempValue(158, 367, data.intakeTempF, &fonts::FreeSansBold18pt7b, &fonts::FreeSansBold9pt7b, COL_TEXT_PRI);
    drawVoltValue(308, 367, data.batteryVolt, "%.1f", &fonts::FreeSansBold18pt7b, &fonts::FreeSansBold9pt7b,
                  getVoltColor(data.batteryVolt));
}

void RoundGaugeUI::renderTpmsLargePage(const FlexVehicleData& data) {
    char buf[16];

    // Header
    _canvas.setFont(&fonts::FreeSansBold12pt7b);
    _canvas.setTextDatum(top_center);
    _canvas.setTextColor(COL_FORD_BLUE);
    _canvas.drawString("TIRE PRESSURE", CENTER_X, 48);

    _canvas.setFont(&fonts::DejaVu12);
    _canvas.setTextColor(COL_TEXT_DIM);
    snprintf(buf, sizeof(buf), "TARGET %.0f PSI", TIRE_PSI_TARGET);
    _canvas.drawString(buf, CENTER_X, 74);

    // Clean crosshair grid + central PSI medallion
    _canvas.drawFastHLine(40, 236, PANEL_SIZE - 80, COL_BORDER);
    _canvas.drawFastVLine(CENTER_X, 98, 276, COL_BORDER);

    auto drawBigQuad = [&](int qx, int qy, const char* label, float psi) {
        const uint16_t statusCol = getTireColor(psi);
        const uint16_t tintCol   = getTireTint(psi);
        if (tintCol != COL_SURFACE) {
            _canvas.fillSmoothRoundRect(qx - 74, qy - 56, 148, 112, 16, tintCol);
            _canvas.drawRoundRect(qx - 74, qy - 56, 148, 112, 16, statusCol);
        }

        _canvas.setFont(&fonts::FreeSansBold9pt7b);
        _canvas.setTextDatum(middle_center);
        _canvas.setTextColor(COL_TEXT_SEC);
        _canvas.drawString(label, qx, qy - 40);

        _canvas.setFont(&fonts::DejaVu56);
        _canvas.setTextDatum(middle_center);
        _canvas.setTextColor(statusCol);
        if (psi >= 0.0f) snprintf(buf, sizeof(buf), "%.1f", psi);
        else snprintf(buf, sizeof(buf), "--");
        _canvas.drawString(buf, qx, qy + 4);

        // Target pressure bar (24..46 PSI with tick at 35 PSI)
        drawProgressBar(qx - 48, qy + 38, 96, 6, psi, 24.0f, 46.0f, statusCol, true, TIRE_PSI_TARGET);
    };

    drawBigQuad(142, 166, "FRONT L", data.tireLF);
    drawBigQuad(324, 166, "FRONT R", data.tireRF);
    drawBigQuad(142, 306, "REAR L",  data.tireLR);
    drawBigQuad(324, 306, "REAR R",  data.tireRR);

    // Central medallion drawn last so it sits cleanly over the crosshair intersection
    _canvas.fillSmoothCircle(CENTER_X, 236, 22, COL_BG);
    _canvas.drawCircle(CENTER_X, 236, 21, COL_BORDER);
    _canvas.setFont(&fonts::FreeSansBold9pt7b);
    _canvas.setTextDatum(middle_center);
    _canvas.setTextColor(COL_TEXT_DIM);
    _canvas.drawString("PSI", CENTER_X, 237);
}

void RoundGaugeUI::renderTempsLargePage(const FlexVehicleData& data) {
    _canvas.setFont(&fonts::FreeSansBold12pt7b);
    _canvas.setTextDatum(top_center);
    _canvas.setTextColor(COL_FORD_BLUE);
    _canvas.drawString("3.5L / 6F50 VITALS", CENTER_X, 50);

    constexpr int cardX = 79;
    constexpr int cardW = 308;
    constexpr int cardH = 66;

    auto drawVitalCardFrame = [&](int y, const char* title, const char* subtitle,
                                  uint16_t accentCol, bool isAlert) {
        const uint16_t bgCol = isAlert
            ? (accentCol == COL_CRIT_RED ? COL_TINT_RED : COL_TINT_AMBER)
            : COL_PANEL;
        _canvas.fillSmoothRoundRect(cardX, y, cardW, cardH, 14, bgCol);
        _canvas.drawRoundRect(cardX, y, cardW, cardH, 14, isAlert ? accentCol : COL_BORDER);

        // Left vertical accent pill
        _canvas.fillSmoothRoundRect(cardX + 11, y + 12, 5, cardH - 24, 2, accentCol);

        _canvas.setFont(&fonts::FreeSansBold12pt7b);
        _canvas.setTextDatum(middle_left);
        _canvas.setTextColor(COL_TEXT_PRI);
        _canvas.drawString(title, cardX + 26, y + 22);

        _canvas.setFont(&fonts::DejaVu12);
        _canvas.setTextDatum(middle_left);
        _canvas.setTextColor(COL_TEXT_DIM);
        _canvas.drawString(subtitle, cardX + 26, y + 42);
    };

    // Row 1: 6F50 Transmission Fluid Temp
    {
        const int y = 88;
        const uint16_t col = getTransColor(data.transTempF);
        const bool alert = (col == COL_WARN_AMBER || col == COL_CRIT_RED);
        drawVitalCardFrame(y, "TRANS", "6F50 FLUID", col, alert);
        drawTempValue(cardX + cardW - 16, y + 28, data.transTempF,
                      &fonts::FreeSansBold24pt7b, &fonts::FreeSansBold12pt7b, col, true);
        drawProgressBar(cardX + 26, y + 56, cardW - 42, 4, data.transTempF, 100.0f, 250.0f, col);
    }

    // Row 2: Engine Coolant Temp
    {
        const int y = 164;
        const uint16_t col = getCoolantColor(data.coolantTempF);
        const bool alert = (col == COL_WARN_AMBER || col == COL_CRIT_RED);
        drawVitalCardFrame(y, "COOLANT", "ENGINE", col, alert);
        drawTempValue(cardX + cardW - 16, y + 28, data.coolantTempF,
                      &fonts::FreeSansBold24pt7b, &fonts::FreeSansBold12pt7b, col, true);
        drawProgressBar(cardX + 26, y + 56, cardW - 42, 4, data.coolantTempF, 120.0f, 245.0f, col);
    }

    // Row 3: Intake Air Temp
    {
        const int y = 240;
        const uint16_t valCol = (data.intakeTempF > -100.0f) ? COL_TEXT_PRI : COL_TEXT_DIM;
        drawVitalCardFrame(y, "INTAKE", "AIR TEMP", COL_FORD_BLUE, false);
        drawTempValue(cardX + cardW - 16, y + 28, data.intakeTempF,
                      &fonts::FreeSansBold24pt7b, &fonts::FreeSansBold12pt7b, valCol, true);
        drawProgressBar(cardX + 26, y + 56, cardW - 42, 4, data.intakeTempF, 20.0f, 150.0f, COL_FORD_BLUE);
    }

    // Row 4: Battery / Alternator Voltage
    {
        const int y = 316;
        const uint16_t col = getVoltColor(data.batteryVolt);
        const bool alert = (col == COL_WARN_AMBER || col == COL_CRIT_RED);
        drawVitalCardFrame(y, "BATTERY", "SYSTEM", col, alert);
        drawVoltValue(cardX + cardW - 16, y + 28, data.batteryVolt, "%.2f",
                      &fonts::FreeSansBold24pt7b, &fonts::FreeSansBold12pt7b, col, true);
        drawProgressBar(cardX + 26, y + 56, cardW - 42, 4, data.batteryVolt, 11.0f, 15.0f, col);
    }
}

void RoundGaugeUI::renderDebugLogPage(const VgateObdBle& obd) {
    _canvas.setFont(&fonts::FreeSansBold12pt7b);
    _canvas.setTextDatum(top_center);
    _canvas.setTextColor(COL_FORD_BLUE);
    _canvas.drawString("BLE / ELM DEBUG LOG", CENTER_X, 50);

    // Clean recessed terminal container inside circular safe zone
    constexpr int boxX = 76;
    constexpr int boxY = 84;
    constexpr int boxW = 314;
    constexpr int boxH = 298;
    _canvas.fillSmoothRoundRect(boxX, boxY, boxW, boxH, 16, COL_SURFACE);
    _canvas.drawRoundRect(boxX, boxY, boxW, boxH, 16, COL_BORDER);

    String lines[VgateObdBle::MAX_LOG_LINES];
    int count = 0;
    obd.getLogLines(lines, count);

    _canvas.setClipRect(boxX + 10, boxY + 8, boxW - 20, boxH - 16);
    _canvas.setFont(&fonts::DejaVu12);
    _canvas.setTextDatum(top_left);

    const int startY = boxY + 14;
    const int lineH  = 21;
    for (int i = 0; i < count; ++i) {
        const String& ln = lines[i];
        uint16_t col = COL_TEXT_PRI;
        if (ln.startsWith("ERR") || ln.indexOf("Fail") >= 0 || ln.indexOf("No reply") >= 0) {
            col = COL_CRIT_RED;
        } else if (ln.startsWith("RX:") || ln.startsWith("LOCKED") || ln.indexOf("Ready") >= 0 || ln.startsWith("LF:")) {
            col = COL_OK_GREEN;
        } else if (ln.startsWith("Probe") || ln.startsWith("TX") || ln.startsWith("Found")) {
            col = COL_WARN_AMBER;
        } else if (ln.startsWith("Sub") || ln.startsWith("Svcs") || ln.startsWith("MAC")) {
            col = COL_FORD_BLUE;
        }
        _canvas.setTextColor(col);
        _canvas.drawString(ln, boxX + 14, startY + i * lineH);
    }
    _canvas.clearClipRect();
}

uint16_t RoundGaugeUI::getTireColor(float psi) const {
    if (psi < 0.0f) return COL_TEXT_DIM;
    if (psi <= TIRE_PSI_LOW_CRIT || psi >= TIRE_PSI_HIGH_CRIT) return COL_CRIT_RED;
    if (psi <= TIRE_PSI_LOW_WARN || psi >= TIRE_PSI_HIGH_WARN) return COL_WARN_AMBER;
    return COL_OK_GREEN;
}

uint16_t RoundGaugeUI::getTireTint(float psi) const {
    if (psi < 0.0f) return COL_SURFACE;
    if (psi <= TIRE_PSI_LOW_CRIT || psi >= TIRE_PSI_HIGH_CRIT) return COL_TINT_RED;
    if (psi <= TIRE_PSI_LOW_WARN || psi >= TIRE_PSI_HIGH_WARN) return COL_TINT_AMBER;
    return COL_SURFACE;
}

uint16_t RoundGaugeUI::getTransColor(float tempF) const {
    if (tempF < -100.0f) return COL_TEXT_DIM;
    if (tempF >= TRANS_TEMP_CRIT_F) return COL_CRIT_RED;
    if (tempF >= TRANS_TEMP_WARN_F) return COL_WARN_AMBER;
    return COL_OK_GREEN;
}

uint16_t RoundGaugeUI::getCoolantColor(float tempF) const {
    if (tempF < -100.0f) return COL_TEXT_DIM;
    if (tempF >= COOLANT_TEMP_CRIT_F) return COL_CRIT_RED;
    if (tempF >= COOLANT_TEMP_WARN_F) return COL_WARN_AMBER;
    return COL_OK_GREEN;
}

uint16_t RoundGaugeUI::getVoltColor(float volt) const {
    if (volt <= 0.0f) return COL_TEXT_DIM;
    if (volt <= BATT_VOLT_LOW_CRIT) return COL_CRIT_RED;
    if (volt <= BATT_VOLT_LOW_WARN) return COL_WARN_AMBER;
    return COL_OK_GREEN;
}
