#pragma once
#define LGFX_USE_V1
#include <LovyanGFX.hpp>

class LGFX : public lgfx::LGFX_Device {
    lgfx::Panel_ILI9341 _panel_ili;
    lgfx::Panel_ST7789  _panel_st;
    lgfx::Bus_SPI       _bus_instance;
    lgfx::Light_PWM     _light_instance;
    lgfx::Touch_XPT2046 _touch_instance;

public:
    LGFX(void) {
        {
            auto cfg = _bus_instance.config();
            cfg.spi_host    = HSPI_HOST;
            cfg.spi_mode    = 0;
            cfg.freq_write  = 40000000; // 40 МГц — максимальная стабильная скорость
            cfg.freq_read   = 16000000;
            cfg.spi_3wire   = false;
            cfg.use_lock    = true;
            cfg.dma_channel = SPI_DMA_CH_AUTO;
            cfg.pin_sclk    = 14;
            cfg.pin_mosi    = 13;
            cfg.pin_miso    = 12;
            cfg.pin_dc      = 2;
            _bus_instance.config(cfg);
            _panel_ili.setBus(&_bus_instance);
            _panel_st.setBus(&_bus_instance);
        }
        {
            auto cfg = _light_instance.config();
            cfg.pin_bl      = 21;
            cfg.invert      = false;
            cfg.freq        = 44100;
            cfg.pwm_channel = 7;
            _light_instance.config(cfg);
            _panel_ili.setLight(&_light_instance);
            _panel_st.setLight(&_light_instance);
        }
        {
            auto cfg = _touch_instance.config();
            cfg.x_min           = 3900;
            cfg.x_max           = 300;
            cfg.y_min           = 200;
            cfg.y_max           = 3700;
            cfg.pin_int         = 36;
            cfg.bus_shared      = false;
            cfg.offset_rotation = 2;
            cfg.spi_host        = VSPI_HOST;
            cfg.freq            = 2500000;
            cfg.pin_sclk        = 25;
            cfg.pin_mosi        = 32;
            cfg.pin_miso        = 39;
            cfg.pin_cs          = 33;
            _touch_instance.config(cfg);
            _panel_ili.setTouch(&_touch_instance);
            _panel_st.setTouch(&_touch_instance);
        }
        selectPanel(false, false, false);
    }

    void selectPanel(bool use_st7789, bool invert_colors, bool rgb_order) {
        {
            auto tcfg = _touch_instance.config();
            tcfg.offset_rotation = use_st7789 ? 0 : 2;
            _touch_instance.config(tcfg);
        }
        if (use_st7789) {
            auto cfg = _panel_st.config();
            cfg.pin_cs          = 15;
            cfg.pin_rst         = -1;
            cfg.pin_busy        = -1;
            cfg.panel_width     = 240;
            cfg.panel_height    = 320;
            cfg.memory_width    = 240;
            cfg.memory_height   = 320;
            cfg.offset_x        = 0;
            cfg.offset_y        = 0;
            cfg.offset_rotation = 0;
            cfg.readable        = true;
            cfg.invert          = invert_colors;
            cfg.rgb_order       = rgb_order;
            cfg.dlen_16bit      = false;
            cfg.bus_shared      = false;
            _panel_st.config(cfg);
            setPanel(&_panel_st);
        } else {
            auto cfg = _panel_ili.config();
            cfg.pin_cs          = 15;
            cfg.pin_rst         = -1;
            cfg.pin_busy        = -1;
            cfg.panel_width     = 240;
            cfg.panel_height    = 320;
            cfg.offset_x        = 0;
            cfg.offset_y        = 0;
            cfg.offset_rotation = 0;
            cfg.readable        = true;
            cfg.invert          = invert_colors;
            cfg.rgb_order       = rgb_order;
            cfg.dlen_16bit      = false;
            cfg.bus_shared      = false;
            _panel_ili.config(cfg);
            setPanel(&_panel_ili);
        }
    }
};
