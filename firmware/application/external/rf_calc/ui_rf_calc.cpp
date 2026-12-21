/*
 * ARMED-GHOST-v7 RF Calc Implementation (Zero-libm Integer FSPL & Power Table)
 */
#include "ui_rf_calc.hpp"
#include "theme.hpp"

namespace ui::external_app::rf_calc {

static std::string u64s(uint64_t v) {
    if (v == 0) return "0";
    char b[24]; size_t n = 0;
    while (v > 0 && n < sizeof(b)) { b[n++] = static_cast<char>('0' + (v % 10ULL)); v /= 10ULL; }
    std::string s;
    while (n > 0) s.push_back(b[--n]);
    return s;
}

static std::string i32s(int32_t v) {
    if (v < 0) return "-" + u64s(static_cast<uint64_t>(-v));
    return u64s(static_cast<uint64_t>(v));
}

// 10^(r/20) * 1000 for r = 0..19 dB (exact integer table for FSPL distance without libm pow!)
static const uint16_t POW10_20_X1000[20] = {
    1000, 1122, 1259, 1413, 1585, 1778, 1995, 2239, 2512, 2818,
    3162, 3548, 3981, 4467, 5012, 5623, 6310, 7079, 7943, 8913
};

// FSPL(1 meter) in dB = 20*log10(f_MHz) - 27.55
static const int16_t FSPL_1M_DB[7] = {
    16,  // 144 MHz  -> 15.6 dB
    22,  // 315 MHz  -> 22.4 dB
    25,  // 433.9 MHz -> 25.2 dB
    32,  // 915 MHz  -> 31.7 dB
    36,  // 1575 MHz -> 36.4 dB
    40,  // 2437 MHz -> 40.2 dB
    48,  // 5800 MHz -> 47.7 dB
};

static const char* const BAND_TIPS[7] = {
    "VHF 2m: APRS 144.39 / FM",
    "US Keyfob, TPMS, Garage",
    "ISM Sensors, Audio Bugs",
    "LoRa, Meshtastic, ELRS",
    "GPS L1 1575.42 MHz GNSS",
    "Wi-Fi, BLE, 2.4G Cams/RC",
    "5.8G FPV Video & Cams",
};

RfCalcView::RfCalcView(ui::NavigationView& nav) : nav_{nav} {
    add_children({&lbl_b, &opt_band, &lbl_tx, &opt_tx, &lbl_rx, &nf_rx,
                  &txt_div1, &txt_fspl, &txt_dist, &txt_pwr,
                  &txt_div2, &txt_r1, &txt_r2, &txt_r3, &txt_r4, &txt_r5, &btn_done});

    txt_div1.set_style(ui::Theme::getInstance()->fg_yellow);
    txt_div2.set_style(ui::Theme::getInstance()->fg_yellow);
    txt_fspl.set_style(ui::Theme::getInstance()->fg_cyan);
    txt_dist.set_style(ui::Theme::getInstance()->fg_green);
    txt_pwr.set_style(ui::Theme::getInstance()->fg_cyan);
    txt_r5.set_style(ui::Theme::getInstance()->fg_green);

    opt_band.set_selected_index(2, false);  // 433.9M default
    opt_tx.set_selected_index(2, false);    // +10 dBm (10 mW) default
    nf_rx.set_value(-55);

    opt_band.on_change = [this](size_t, ui::OptionsField::value_t) { recalc(); };
    opt_tx.on_change   = [this](size_t, ui::OptionsField::value_t) { recalc(); };
    nf_rx.on_change    = [this](int32_t) { recalc(); };
    btn_done.on_select = [this](ui::Button&) { nav_.pop(); };

    recalc();
}

void RfCalcView::focus() { opt_band.focus(); }

void RfCalcView::recalc() {
    size_t bi = opt_band.selected_index();
    if (bi >= 7) bi = 2;
    int32_t tx_dbm = static_cast<int32_t>(opt_tx.selected_index_value());
    int32_t rx_dbm = nf_rx.value();
    int32_t loss = tx_dbm - rx_dbm;
    if (loss < 0) loss = 0;

    int32_t excess = loss - FSPL_1M_DB[bi];
    uint64_t dist_m = 1;
    if (excess > 0) {
        int32_t decades = excess / 20;
        int32_t rem = excess % 20;
        if (decades > 5) decades = 5;
        uint64_t mult = 1;
        for (int32_t i = 0; i < decades; ++i) mult *= 10ULL;
        dist_m = (mult * POW10_20_X1000[rem] + 500ULL) / 1000ULL;
        if (dist_m == 0) dist_m = 1;
    }
    uint64_t dist_ft = (dist_m * 3281ULL) / 1000ULL;

    txt_fspl.set("Path Loss: " + i32s(loss) + " dB (1m:" + i32s(FSPL_1M_DB[bi]) + ")");
    if (dist_m >= 1000ULL) {
        txt_dist.set("Range: ~" + u64s(dist_m / 1000ULL) + "." + u64s((dist_m % 1000ULL) / 100ULL) + " km");
    } else {
        txt_dist.set("Range: ~" + u64s(dist_m) + " m (" + u64s(dist_ft) + " ft)");
    }
    txt_pwr.set(BAND_TIPS[bi]);
}

}  // namespace ui::external_app::rf_calc
