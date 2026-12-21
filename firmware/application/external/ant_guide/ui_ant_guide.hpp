#ifndef __UI_ANT_GUIDE_HPP__
#define __UI_ANT_GUIDE_HPP__

#include "ui.hpp"
#include "ui_widget.hpp"
#include "ui_freq_field.hpp"
#include "ui_navigation.hpp"
#include "receiver_model.hpp"

#include <cstdint>
#include <string>

namespace ui::external_app::ant_guide {

class AntGuideView : public ui::View {
   public:
    explicit AntGuideView(ui::NavigationView& nav);
    void focus() override;
    std::string title() const override { return "Antenna Advisor"; }

   private:
    ui::NavigationView& nav_;
    int64_t freq_hz_{433920000LL};
    uint8_t rec_lna_{24};
    uint8_t rec_vga_{24};
    bool rec_amp_{false};

    void update_advice();

    ui::Text lbl_band{{6, 8, 52, 16}, "Band:"};
    ui::OptionsField opt_band{
        {60, 8}, 22,
        {
            {"Airband (118-137M)", 0},
            {"NOAA/VHF (150-174M)", 1},
            {"Keyfob/TPMS (315M)", 2},
            {"ISM/Sensors (433.9M)", 3},
            {"GMRS/UHF (450-512M)", 4},
            {"Cell/P25 (700-860M)", 5},
            {"LoRa/RFID (902-928M)", 6},
            {"ADS-B Planes (1090M)", 7},
            {"WiFi/BLE/DJI (2.4G)", 8},
            {"FPV/SpyCam (5.8G)", 9},
        }};

    ui::Text lbl_freq{{6, 32, 52, 16}, "Freq:"};
    ui::FrequencyField fld_freq{{60, 32}};

    ui::Text txt_div1{{4, 56, 232, 16}, "--- RECOMMENDED ANTENNA ---"};
    ui::Text txt_ant1{{6, 76, 228, 16}, "Primary: --"};
    ui::Text txt_ant2{{6, 94, 228, 16}, "DF/Dir : --"};
    ui::Text txt_len1{{6, 114, 228, 16}, "1/4 Whip: --"};
    ui::Text txt_len2{{6, 132, 228, 16}, "1/2 Dip : --"};

    ui::Text txt_div2{{4, 156, 232, 16}, "--- OPTIMAL HACKRF GAIN ---"};
    ui::Text txt_gain{{6, 176, 228, 16}, "AMP:OFF LNA:24 VGA:24"};
    ui::Text txt_note{{6, 194, 228, 16}, "Tip: --"};

    ui::Button btn_apply{{12, 222, 216, 34}, "APPLY GAIN & FREQ TO RX"};
    ui::Text txt_ok{{6, 262, 228, 16}, "Pick band or enter MHz"};
    ui::Button btn_done{{60, 280, 120, 22}, "DONE"};
};

}  // namespace ui::external_app::ant_guide

#endif
