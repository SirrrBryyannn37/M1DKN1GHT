/*
 * ARMED-GHOST-v9 TouchPaint - Interactive Touchscreen RF Waterfall Studio Header
 */
#ifndef __UI_TOUCH_PAINT_HPP__
#define __UI_TOUCH_PAINT_HPP__

#include "ui.hpp"
#include "ui_widget.hpp"
#include "ui_freq_field.hpp"
#include "ui_navigation.hpp"
#include "app_settings.hpp"
#include "radio_state.hpp"
#include "baseband_api.hpp"
#include "message.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace ui::external_app::touch_paint {

static constexpr uint16_t GRID_W = 32;
static constexpr uint16_t GRID_H = 20;
static constexpr uint16_t TX_WIDTH = 128;  // 32 cells * 4 bins/cell

class PaintCanvas : public ui::Widget {
   public:
    explicit PaintCanvas(ui::Rect parent_rect) : ui::Widget{parent_rect} {}

    PaintCanvas(const PaintCanvas&) = delete;
    PaintCanvas& operator=(const PaintCanvas&) = delete;

    void paint(ui::Painter& painter) override;
    bool on_touch(const ui::TouchEvent event) override;

    void set_grid(std::array<uint32_t, GRID_H>* rows) { rows_ = rows; set_dirty(); }
    void set_erase(bool e) { erase_mode_ = e; }
    void set_tx_row(int16_t row) {
        if (tx_row_ != row) {
            tx_row_ = row;
            set_dirty();
        }
    }

   private:
    std::array<uint32_t, GRID_H>* rows_{nullptr};
    bool erase_mode_{false};
    int16_t tx_row_{-1};
};

class TouchPaintView : public ui::View {
   public:
    explicit TouchPaintView(ui::NavigationView& nav);
    ~TouchPaintView();

    TouchPaintView(const TouchPaintView&) = delete;
    TouchPaintView& operator=(const TouchPaintView&) = delete;

    void focus() override;

    std::string title() const override { return "TouchPaint RF"; }

   private:
    void load_stamp(size_t idx);
    void invert_canvas();
    void clear_canvas();
    void begin_tx();
    void start_fifo_stream();
    void stop_tx();
    void on_frame_sync();

    ui::NavigationView& nav_;
    TxRadioState radio_state_{433920000, 1750000, 2000000};
    app_settings::SettingsManager settings_{
        "tx_touch_paint", app_settings::Mode::TX};

    std::array<uint32_t, GRID_H> grid_{};
    size_t stamp_idx_{0};
    bool erase_mode_{false};
    bool tx_active_{false};
    uint16_t tx_line_{0};
    systime_t tx_start_time_{0};
    SpectrumPainterFIFO* fifo_{nullptr};
    std::vector<uint8_t> tx_line_buf_{};
    std::vector<uint8_t> tx_zero_buf_{};

    // Row 0 (y=0..15): TX Freq, Gain, Amp, BW
    ui::TxFrequencyField field_frequency{{0, 0}, nav_};
    ui::Text lbl_g{{84, 0, 16, 16}, "G:"};
    ui::NumberField field_gain{{100, 0}, 2, {0, 47}, 1, ' '};
    ui::Text lbl_a{{120, 0, 16, 16}, "A:"};
    ui::NumberField field_amp{{136, 0}, 2, {0, 14}, 14, ' '};
    ui::OptionsField field_bw{
        {160, 0},
        5,
        {
            {" 100k", 100000},
            {" 500k", 500000},
            {"  1M ", 1000000},
            {"  2M ", 2000000},
        }};

    // Row 1 (y=16..31): Duration, Loop, Brush status
    ui::Text lbl_dur{{0, 16, 32, 16}, "DUR:"};
    ui::NumberField field_dur{{32, 16}, 2, {3, 30}, 1, ' '};
    ui::Text lbl_sec{{52, 16, 16, 16}, "s"};
    ui::Checkbox check_loop{{72, 16}, 4, "LOOP", true};
    ui::Text txt_mode{{146, 16, 94, 16}, "BRUSH: DRAW"};

    // Interactive Touchscreen 32x20 Pixel Grid (y=36..175 -> 224 x 140)
    PaintCanvas canvas{{8, 36, 224, 140}};

    // Progress bar + Status (y=180..211)
    ui::ProgressBar progressbar{{8, 180, 224, 12}};
    ui::Text txt_status{{4, 195, 232, 16}, "DRAW ON GRID -> TX WATERFALL"};

    // Bottom Control Deck (y=214..298)
    ui::Button btn_stamp{{4, 214, 56, 36}, "STAMP"};
    ui::Button btn_brush{{64, 214, 56, 36}, "ERASE"};
    ui::Button btn_inv{{124, 214, 54, 36}, "INV"};
    ui::Button btn_clear{{182, 214, 54, 36}, "CLR"};

    ui::Button btn_tx{{4, 256, 232, 42}, "TX SPECTRUM PAINT"};

    MessageHandlerRegistration msg_fifo_cfg_{
        Message::ID::SpectrumPainterBufferResponseConfigure,
        [this](const Message* const p) {
            const auto msg = static_cast<const SpectrumPainterBufferConfigureResponseMessage*>(p);
            this->fifo_ = msg->fifo;
            this->start_fifo_stream();
        }};

    MessageHandlerRegistration msg_frame_sync_{
        Message::ID::DisplayFrameSync,
        [this](const Message* const) {
            this->on_frame_sync();
        }};
};

}  // namespace ui::external_app::touch_paint

#endif
