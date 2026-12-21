#ifndef __UI_RF_CALC_HPP__
#define __UI_RF_CALC_HPP__

#include "ui.hpp"
#include "ui_widget.hpp"
#include "ui_navigation.hpp"

#include <cstdint>
#include <string>

namespace ui::external_app::rf_calc {

class RfCalcView : public ui::View {
   public:
    explicit RfCalcView(ui::NavigationView& nav);
    void focus() override;
    std::string title() const override { return "RF Calc & Ref"; }

   private:
    ui::NavigationView& nav_;
    void recalc();

    ui::Text lbl_b{{4, 6, 48, 16}, "Band:"};
    ui::OptionsField opt_band{
        {54, 6}, 22,
        {
            {"144M VHF (2m)",      0},
            {"315M Keyfob/TPMS",   1},
            {"433.9M ISM/Bug",     2},
            {"915M LoRa/ELRS",     3},
            {"1.575G GPS L1",      4},
            {"2.437G WiFi/Cam",    5},
            {"5.800G FPV Video",   6},
        }};

    ui::Text lbl_tx{{4, 28, 64, 16}, "TX dBm:"};
    ui::OptionsField opt_tx{
        {70, 28}, 19,
        {
            {"-10 dBm (0.1 mW)",  -10},
            {"  0 dBm (1 mW)",      0},
            {"+10 dBm (10 mW)",    10},
            {"+14 dBm (25 mW)",    14},
            {"+20 dBm (100 mW)",   20},
            {"+24 dBm (250 mW)",   24},
            {"+30 dBm (1 W)",      30},
        }};

    ui::Text lbl_rx{{4, 50, 64, 16}, "RX dBm:"};
    ui::NumberField nf_rx{{70, 50}, 4, {-105, -10}, 2, ' '};

    ui::Text txt_div1{{4, 74, 232, 16}, "--- FOXHUNT FSPL EST ---"};
    ui::Text txt_fspl{{6, 94, 228, 16}, "Path Loss: -- dB"};
    ui::Text txt_dist{{6, 114, 228, 16}, "Est Range: -- m (-- ft)"};
    ui::Text txt_pwr{{6, 134, 228, 16}, "TX Power : --"};

    ui::Text txt_div2{{4, 158, 232, 16}, "--- US BAND CHEAT CARD ---"};
    ui::Text txt_r1{{6, 178, 228, 16}, "121.5 Air | 156.8 Marine"};
    ui::Text txt_r2{{6, 196, 228, 16}, "162.4-55 NOAA | 315/433 Fob"};
    ui::Text txt_r3{{6, 214, 228, 16}, "1.2G/2.4G/5.8G Analog Cams"};
    ui::Text txt_r4{{6, 232, 228, 16}, "1575.4 GPS L1 | 1090 ADS-B"};
    ui::Text txt_r5{{6, 250, 228, 16}, "+6dB loss = 2x distance"};

    ui::Button btn_done{{56, 272, 128, 26}, "DONE / HOME"};
};

}  // namespace ui::external_app::rf_calc

#endif
