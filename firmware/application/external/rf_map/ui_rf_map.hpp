#ifndef __UI_RF_MAP_HPP__
#define __UI_RF_MAP_HPP__

#include "ui.hpp"
#include "ui_widget.hpp"
#include "ui_navigation.hpp"

#include <array>
#include <cstdint>
#include <string>

namespace ui::external_app::rf_map {

static constexpr size_t MAX_FIXES = 6;

struct BearingFix {
    int16_t x;     // meters/units east (-80..+80)
    int16_t y;     // meters/units north (-80..+80)
    int16_t brg;   // compass bearing deg (0=N, 90=E, 180=S, 270=W)
    int16_t rssi;  // measured dB
};

class TacticalMapCanvas : public ui::Widget {
   public:
    explicit TacticalMapCanvas(ui::Rect r) : ui::Widget{r} {}
    void paint(ui::Painter& painter) override;
    void set_data(size_t count, const std::array<BearingFix, MAX_FIXES>& fixes,
                  bool solved, int16_t est_x, int16_t est_y);

   private:
    size_t count_{0};
    std::array<BearingFix, MAX_FIXES> fixes_{};
    bool solved_{false};
    int16_t est_x_{0};
    int16_t est_y_{0};
};

class RfMapView : public ui::View {
   public:
    explicit RfMapView(ui::NavigationView& nav);
    void focus() override;
    std::string title() const override { return "FoxMap DF Grid"; }

   private:
    ui::NavigationView& nav_;
    size_t count_{0};
    std::array<BearingFix, MAX_FIXES> fixes_{};
    bool solved_{false};
    int16_t est_x_{0};
    int16_t est_y_{0};
    int16_t spread_{0};

    void add_fix();
    void load_demo();
    void clear_all();
    void solve_target();
    void save_csv_kml();
    void refresh_ui();

    TacticalMapCanvas map_{{8, 4, 224, 144}};

    ui::Text txt_est{{4, 152, 232, 16}, "Target: Add >=2 bearings"};
    ui::Text txt_fix{{4, 168, 232, 16}, "Fixes: 0/6 (0=N 90=E)"};

    ui::Text lbl_x{{4, 188, 20, 16}, "X:"};
    ui::NumberField nf_x{{22, 188}, 4, {-80, 80}, 5, ' '};
    ui::Text lbl_y{{60, 188, 20, 16}, "Y:"};
    ui::NumberField nf_y{{78, 188}, 4, {-80, 80}, 5, ' '};
    ui::Text lbl_b{{116, 188, 36, 16}, "Brg:"};
    ui::NumberField nf_b{{152, 188}, 3, {0, 355}, 5, '0'};
    ui::Text lbl_d{{182, 188, 24, 16}, "dB:"};
    ui::NumberField nf_d{{206, 188}, 3, {-95, -5}, 5, ' '};

    ui::Button btn_add{{4, 212, 112, 28}, "ADD FIX"};
    ui::Button btn_demo{{124, 212, 112, 28}, "3-FIX DEMO"};
    ui::Button btn_save{{4, 246, 112, 28}, "SAVE CSV/KML"};
    ui::Button btn_clr{{124, 246, 112, 28}, "CLEAR MAP"};
    ui::Text txt_stat{{4, 280, 232, 16}, "Pair w/ RF Radar bearings"};
};

}  // namespace ui::external_app::rf_map

#endif
