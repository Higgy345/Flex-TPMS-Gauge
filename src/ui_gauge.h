#pragma once
#include <Arduino.h>
#include "display_config.h"
#include "obd_ble.h"

enum class GaugePage : uint8_t {
    ALL_IN_ONE  = 0,  // Default boot screen: Car silhouette + 4 tires + temps/volts
    TPMS_LARGE  = 1,
    TEMPS_LARGE = 2,
    DEBUG_LOG   = 3,  // Verbose troubleshooting log (accessible via BOOT button)
    PAGE_COUNT  = 4
};

class RoundGaugeUI {
public:
    bool begin();
    void render(const VgateObdBle& obd);
    void nextPage();
    GaugePage getPage() const { return _page; }

private:
    static constexpr int PANEL_SIZE = 466;
    static constexpr int CENTER_X   = PANEL_SIZE / 2;
    static constexpr int CENTER_Y   = PANEL_SIZE / 2;

    LGFX_RoundTFT _tft;
    LGFX_Sprite   _canvas;
    GaugePage     _page = GaugePage::ALL_IN_ONE;

    void drawOuterBezel(const FlexVehicleData& data);
    void drawStatusPill(const FlexVehicleData& data);
    void drawPageDots();
    void drawFlexCarIcon(int cx, int cy, const FlexVehicleData& data);

    void drawProgressBar(int x, int y, int w, int h, float value, float minVal, float maxVal,
                         uint16_t fillCol, bool hasTargetTick = false, float targetVal = 0.0f);
    void drawTempValue(int cx, int cy, float tempF, const lgfx::IFont* valFont,
                       const lgfx::IFont* unitFont, uint16_t valCol, bool rightAlign = false);
    void drawVoltValue(int cx, int cy, float volt, const char* fmt, const lgfx::IFont* valFont,
                       const lgfx::IFont* unitFont, uint16_t valCol, bool rightAlign = false);

    void renderDebugLogPage(const VgateObdBle& obd);
    void renderAllInOnePage(const FlexVehicleData& data);
    void renderTpmsLargePage(const FlexVehicleData& data);
    void renderTempsLargePage(const FlexVehicleData& data);

    bool hasCriticalAlert(const FlexVehicleData& data) const;
    bool hasWarningAlert(const FlexVehicleData& data) const;

    uint16_t getTireColor(float psi) const;
    uint16_t getTireTint(float psi) const;
    uint16_t getTransColor(float tempF) const;
    uint16_t getCoolantColor(float tempF) const;
    uint16_t getVoltColor(float volt) const;
};
