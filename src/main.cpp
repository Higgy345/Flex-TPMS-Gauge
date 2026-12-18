#include <Arduino.h>
#include "config.h"
#include "obd_ble.h"
#include "ui_gauge.h"

VgateObdBle obd;
RoundGaugeUI gauge;

// Background FreeRTOS task for BLE scanning & ELM327 polling
// Keeps the round AMOLED UI and BOOT button responsive during OBD waits.
void obdTask(void* pvParameters) {
    for (;;) {
        obd.update();
        vTaskDelay(pdMS_TO_TICKS(50));
    }
}

void handleBootButton() {
    static bool lastBtnState = HIGH;
    static uint32_t pressStartMs = 0;
    static bool longPressHandled = false;

    bool currentState = digitalRead(PIN_BOOT_BTN);
    uint32_t now = millis();

    if (lastBtnState == HIGH && currentState == LOW) {
        // Button just pressed
        pressStartMs = now;
        longPressHandled = false;
    } else if (lastBtnState == LOW && currentState == LOW) {
        // Button held down >= 1200ms -> Toggle Demo / Live Mode
        if (!longPressHandled && (now - pressStartMs >= 1200)) {
            longPressHandled = true;
            obd.toggleDemoMode();
        }
    } else if (lastBtnState == LOW && currentState == HIGH) {
        // Button released -> Short press switches gauge screen
        if (!longPressHandled && (now - pressStartMs >= 40)) {
            gauge.nextPage();
        }
    }

    lastBtnState = currentState;
}

void setup() {
    Serial.begin(115200);
    pinMode(PIN_BOOT_BTN, INPUT_PULLUP);

    // 1. Initialize the onboard 1.75" 466x466 CO5300 AMOLED.
    if (!gauge.begin()) {
        Serial.println("Gauge display startup failed; check the board configuration.");
        while (true) {
            delay(1000);
        }
    }

    // 2. Initialize Vgate iCar Pro BLE 4.0 Client
    obd.begin(START_IN_DEMO_MODE);

    // 3. Start non-blocking OBD polling task
    xTaskCreate(
        obdTask,
        "OBD_BLE_Task",
        8192,
        nullptr,
        1,
        nullptr
    );

    Serial.println("2018 Ford Flex Round Gauge Initialized!");
    Serial.println("- Short-press BOOT (GPIO 0): Cycle Gauge Screens");
    Serial.println("- Long-press BOOT (1.2s): Toggle Bench Demo Mode vs Live BLE");
}

void loop() {
    handleBootButton();

    // Render UI at ~15 FPS
    static uint32_t lastRenderMs = 0;
    uint32_t now = millis();
    if (now - lastRenderMs >= 66) {
        lastRenderMs = now;
        gauge.render(obd);
    }

    delay(10);
}
