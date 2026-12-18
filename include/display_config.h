#pragma once
#define LGFX_USE_V1
#include <LovyanGFX.hpp>
#include "config.h"

class LGFX_RoundTFT : public lgfx::LGFX_Device {
    lgfx::Panel_CO5300  _panel_instance;
    lgfx::Bus_SPI      _bus_instance;

public:
    LGFX_RoundTFT(void) {
        { // Configure the board's four-bit QSPI display bus.
            auto cfg = _bus_instance.config();
            cfg.spi_host   = SPI2_HOST;
            cfg.spi_mode   = 0;
            cfg.freq_write = 40000000;
            cfg.freq_read  = 16000000;
            cfg.spi_3wire  = false;
            cfg.use_lock   = true;
            cfg.dma_channel = SPI_DMA_CH_AUTO;
            cfg.pin_sclk   = PIN_TFT_SCLK;
            cfg.pin_io0    = PIN_TFT_IO0;
            cfg.pin_io1    = PIN_TFT_IO1;
            cfg.pin_io2    = PIN_TFT_IO2;
            cfg.pin_io3    = PIN_TFT_IO3;
            _bus_instance.config(cfg);
            _panel_instance.setBus(&_bus_instance);
        }

        { // Configure the 466x466 CO5300 AMOLED.
            auto cfg = _panel_instance.config();
            cfg.pin_cs           = PIN_TFT_CS;
            cfg.pin_rst          = PIN_TFT_RST;
            cfg.pin_busy         = -1;
            cfg.memory_width     = 480;
            cfg.memory_height    = 480;
            cfg.panel_width      = 466;
            cfg.panel_height     = 466;
            cfg.offset_x         = 6;
            cfg.offset_y         = 0;
            cfg.offset_rotation  = 0;
            cfg.readable         = false;
            cfg.invert           = false;
            cfg.rgb_order        = false;
            cfg.dlen_16bit       = false;
            cfg.bus_shared       = false;
            _panel_instance.config(cfg);
        }

        setPanel(&_panel_instance);
    }
};
