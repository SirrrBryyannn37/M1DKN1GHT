/*
 * M1DKN1GHT TX Forge v1.7.1 - Calibrated Multi-Waveform Lab TX + Live Air Monitor (Plain-English UI)
 */
#include "ui_tx_forge.hpp"

#include "baseband_api.hpp"
#include "portapack.hpp"
#include "radio.hpp"
#include "ui_font_fixed_5x8.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>

using namespace portapack;

namespace ui::external_app::tx_forge {

struct ForgeProfile {
    int64_t freq_hz;
    const char* name;
};

static constexpr ForgeProfile kProfiles[NUM_PROFILES] = {
    {315000000LL,  "315M ISM (CarFob/Garage) "},
    {433920000LL,  "433.9M ISM (Plugs/Remotes)"},
    {915000000LL,  "915M ISM (LoRa/Sensors)  "},
    {2440000000LL, "2.44G ISM (WiFi/BLE Lab) "},
    {146520000LL,  "146.52M 2m Ham Simplex   "},
    {446000000LL,  "446.00M 70cm Ham Simplex "},
};

static const char* wave_short(ForgeWave w) {
    if (w == ForgeWave::CW_CARRIER) return "CW";
    if (w == ForgeWave::FM_TONE) return "FM1K";
    if (w == ForgeWave::AM_TONE) return "AM1K";
    if (w == ForgeWave::NOISE_BENCH) return "NOIS";
    return "OOK";
}

static const char* wave_long(ForgeWave w) {
    if (w == ForgeWave::CW_CARRIER) return "CW CARRIER (Ant/Cable Test)";
    if (w == ForgeWave::FM_TONE) return "FM 1kHz BEEP (Walkie RX Test)";
    if (w == ForgeWave::AM_TONE) return "AM 1kHz BEEP (AM Radio Test)";
    if (w == ForgeWave::NOISE_BENCH) return "BENCH NOISE (Shielded Box!)";
    return "24-BIT OOK (Own Plug/Gate)";
}

void TxForgeCanvas::paint(ui::Painter& painter) {
    const auto r = screen_rect();
    const ui::Color bg{6, 9, 16};
    const ui::Color cobalt{28, 136, 255};
    const ui::Color ice{92, 212, 255};
    const ui::Color navy{10, 24, 54};
    const ui::Color border{24, 62, 136};
    const ui::Color green{0, 232, 136};
    const ui::Color red{255, 52, 64};
    const ui::Color bright{236, 244, 255};
    const ui::Color dim{112, 148, 204};
    const ui::Font& f5 = ui::font::fixed_5x8;
    const ui::Font& f8 = ui::Theme::getInstance()->fg_light->font;

    const ui::Color frame = tx_live_ ? red : (armed_ ? ice : cobalt);
    const ui::Color hbg = tx_live_ ? ui::Color(92, 14, 18) : navy;

    painter.fill_rectangle(r, bg);
    painter.draw_rectangle({r.left() + 2, r.top() + 2, r.width() - 4, r.height() - 4}, frame);
    painter.fill_rectangle({r.left() + 3, r.top() + 3, r.width() - 6, 17}, hbg);
    painter.draw_string({r.left() + 7, r.top() + 7}, f5,
                        tx_live_ ? red : (armed_ ? ice : green), hbg,
                        tx_live_ ? "!! TRANSMITTING RF LIVE (TAP STOP) !!"
                                 : (armed_ ? "TX ARMED -> TAP [TX!] TO SEND"
                                           : "SAFE LISTEN MODE (ZERO TRANSMIT)"));

    // Main Frequency & Plain-English Mode Card (y=24..100)
    const ui::Rect fcard{r.left() + 6, r.top() + 24, r.width() - 12, 76};
    painter.fill_rectangle(fcard, ui::Color(10, 16, 30));
    painter.draw_rectangle(fcard, tx_live_ ? red : border);

    const long mhz = static_cast<long>(freq_hz_ / 1000000LL);
    const long khz = static_cast<long>((freq_hz_ % 1000000LL) / 1000LL);
    char fbuf[26];
    std::snprintf(fbuf, sizeof(fbuf), "%ld.%03ld MHz", mhz, khz);
    painter.draw_string({fcard.left() + 8, fcard.top() + 6}, f8, tx_live_ ? red : ice, ui::Color(10, 16, 30), fbuf);

    // Clear Legal BandGuard Badge
    const ui::Rect bdg{fcard.right() - 78, fcard.top() + 6, 72, 16};
    painter.fill_rectangle(bdg, band_ok_ ? ui::Color(8, 42, 26) : ui::Color(88, 14, 18));
    painter.draw_rectangle(bdg, band_ok_ ? green : red);
    painter.draw_string({bdg.left() + 8, bdg.top() + 4}, f5, band_ok_ ? green : red,
                        band_ok_ ? ui::Color(8, 42, 26) : ui::Color(88, 14, 18),
                        band_ok_ ? "ISM LEGAL" : "BLOCKED!!");

    painter.draw_string({fcard.left() + 8, fcard.top() + 26}, f5, bright, ui::Color(10, 16, 30), prof_name_);
    painter.draw_string({fcard.left() + 8, fcard.top() + 40}, f5, ice, ui::Color(10, 16, 30), wave_long(wave_));

    char pbuf[48];
    if (wave_ == ForgeWave::OOK_24BIT) {
        std::snprintf(pbuf, sizeof(pbuf), "CODE:0x%06lX | PWR:%udB | SENT:%lu",
                      static_cast<unsigned long>(ook_code_ & 0xFFFFFFu),
                      static_cast<unsigned>(gain_db_), static_cast<unsigned long>(tx_bursts_));
    } else {
        std::snprintf(pbuf, sizeof(pbuf), "TONE:%luHz | PWR:%udB | SENT:%lu",
                      static_cast<unsigned long>(tone_hz_),
                      static_cast<unsigned>(gain_db_), static_cast<unsigned long>(tx_bursts_));
    }
    painter.draw_string({fcard.left() + 8, fcard.top() + 56}, f5, tx_live_ ? red : green, ui::Color(10, 16, 30), pbuf);

    // Spectrum Box Title + Live 28-Bar Air Monitor (y=103..180)
    painter.draw_string({r.left() + 8, r.top() + 103}, f5, dim, bg,
                        tx_live_ ? "LIVE RF OUTPUT SHAPE (TX ACTIVE):"
                                 : "LIVE AIR MONITOR (CHECK CLEAR BEFORE TX):");
    const ui::Rect sbox{r.left() + 6, r.top() + 113, r.width() - 12, 67};
    painter.fill_rectangle(sbox, ui::Color(8, 13, 26));
    painter.draw_rectangle(sbox, tx_live_ ? red : border);

    // Subtle horizontal level guides
    painter.fill_rectangle({sbox.left() + 1, static_cast<ui::Coord>(sbox.top() + 22), static_cast<ui::Dim>(sbox.width() - 2), 1}, ui::Color(14, 28, 56));
    painter.fill_rectangle({sbox.left() + 1, static_cast<ui::Coord>(sbox.top() + 44), static_cast<ui::Dim>(sbox.width() - 2), 1}, ui::Color(14, 28, 56));

    for (size_t i = 0; i < BAR_CNT; ++i) {
        const ui::Coord bx = static_cast<ui::Coord>(sbox.left() + 4 + i * 8);
        uint8_t pct = 10;
        if (tx_live_) {
            if (wave_ == ForgeWave::CW_CARRIER) pct = (i >= 12 && i <= 15) ? 92 : 12;
            else if (wave_ == ForgeWave::NOISE_BENCH) pct = static_cast<uint8_t>(40 + (((i * 19 + anim_ * 13) & 31) * 55) / 31);
            else if (wave_ == ForgeWave::OOK_24BIT) pct = (((ook_code_ >> (23 - (i % 24))) & 1u) != 0) ? 85 : 14;
            else {
                const int d = static_cast<int>(i) - 14;
                const int ad = d < 0 ? -d : d;
                pct = static_cast<uint8_t>(std::max(12, 88 - ad * 7 + static_cast<int>((anim_ & 3) * 3)));
            }
        } else if (spec_bars_) {
            pct = (*spec_bars_)[i];
        }
        const int16_t bh = static_cast<int16_t>((static_cast<int32_t>(pct) * 56) / 100);
        if (bh > 0) {
            const ui::Color bc = tx_live_ ? ((pct >= 70) ? red : ice) : ((pct >= 60) ? ice : cobalt);
            painter.fill_rectangle({bx, static_cast<ui::Coord>(sbox.bottom() - 3 - bh), 6, bh}, bc);
        }
    }

    // Guided Plain-English Instruction Box (y=184..224)
    const ui::Rect tcard{r.left() + 6, r.top() + 184, r.width() - 12, 40};
    painter.fill_rectangle(tcard, navy);
    painter.draw_rectangle(tcard, border);
    char t1[48];
    const int rx_dbm = -108 + (static_cast<int>(rx_pct_) * 78) / 100;
    std::snprintf(t1, sizeof(t1), "AIR:%2u%% (%ddBm) PK:%2u%% | WHL=%s",
                  static_cast<unsigned>(rx_pct_), rx_dbm, static_cast<unsigned>(rx_peak_),
                  (wave_ == ForgeWave::OOK_24BIT) ? "HEX" : "MHZ");
    painter.draw_string({tcard.left() + 6, tcard.top() + 5}, f5, ice, navy, t1);
    painter.draw_string({tcard.left() + 6, tcard.top() + 21}, f5, armed_ ? red : green, navy,
                        tx_live_ ? "TRANSMITTING! TAP [STOP] TO END TX"
                                 : (armed_ ? "ARMED! TAP [TX!] TO SEND | [SAFE]=LOCK"
                                           : "HOW TO TX: 1) TAP [ARM?]  2) TAP [TX!]"));

    // Status Footer (y=228..250)
    painter.draw_string({r.left() + 8, r.top() + 228}, f5, err_ ? red : bright, bg, status_);
    painter.draw_string({r.left() + 8, r.top() + 240}, f5, dim, bg, "BENCH/DUMMY LOAD ONLY | LOG:/LOGS/TX_FORGE");
}

TxForgeView::TxForgeView(ui::NavigationView& nav) : nav_{nav} {
    add_children({&canvas, &btn_band, &btn_wave, &btn_gain, &btn_arm, &btn_tx});

    btn_band.on_select = [this](ui::Button&) {
        if (tx_live_) enter_rx("TX STOPPED FOR BAND CHANGE", false);
        prof_idx_ = (prof_idx_ + 1) % NUM_PROFILES;
        freq_hz_ = kProfiles[prof_idx_].freq_hz;
        rx_peak_ = 0;
        receiver_model.set_target_frequency(freq_hz_);
        status_err_ = false;
        status_str_ = std::string("TUNED ") + kProfiles[prof_idx_].name;
        refresh();
    };
    btn_wave.on_select = [this](ui::Button&) {
        if (tx_live_) enter_rx("TX STOPPED FOR WAVEFORM", false);
        wave_ = static_cast<ForgeWave>((static_cast<uint8_t>(wave_) + 1u) % static_cast<uint8_t>(ForgeWave::COUNT));
        update_buttons();
        status_err_ = false;
        status_str_ = std::string("WAVEFORM -> ") + wave_long(wave_);
        refresh();
    };
    btn_gain.on_select = [this](ui::Button&) {
        static constexpr uint8_t kGains[4] = {6, 14, 24, 34};
        uint8_t next = kGains[0];
        for (size_t i = 0; i < 4; ++i) {
            if (gain_db_ < kGains[i]) { next = kGains[i]; break; }
        }
        gain_db_ = std::min<uint8_t>(next, radio::tx_gain_clamp_db());
        if (tx_live_) transmitter_model.set_tx_gain(gain_db_);
        update_buttons();
        refresh();
    };
    btn_arm.on_select = [this](ui::Button&) { toggle_arm(); };
    btn_tx.on_select = [this](ui::Button&) {
        if (tx_live_) enter_rx("TX STOPPED -> BACK TO LISTEN MODE", false);
        else start_tx();
    };

    gain_db_ = std::min<uint8_t>(14, radio::tx_gain_clamp_db());
    update_buttons();
    enter_rx("READY: LISTEN MODE | WHEEL=FREQ/HEX", false);
}

TxForgeView::~TxForgeView() {
    baseband::spectrum_streaming_stop();
    transmitter_model.disable();
    receiver_model.disable();
    baseband::shutdown();
}

void TxForgeView::focus() { btn_band.focus(); }

bool TxForgeView::on_encoder(const ui::EncoderEvent delta) {
    if (wave_ == ForgeWave::OOK_24BIT) {
        ook_code_ = (ook_code_ + static_cast<uint32_t>(delta)) & 0xFFFFFFu;
        refresh();
        return true;
    }
    if (tx_live_) enter_rx("TX STOPPED FOR TUNE", false);
    freq_hz_ += static_cast<int64_t>(delta) * 100000LL;
    if (freq_hz_ < 10000000LL) freq_hz_ = 10000000LL;
    if (freq_hz_ > 5900000000LL) freq_hz_ = 5900000000LL;
    rx_peak_ = 0;
    receiver_model.set_target_frequency(freq_hz_);
    refresh();
    return true;
}

void TxForgeView::enter_rx(const char* msg, bool err) {
    baseband::spectrum_streaming_stop();
    transmitter_model.disable();
    receiver_model.disable();
    baseband::shutdown();
    tx_live_ = false;
    fifo_ = nullptr;

    baseband::run_image(portapack::spi_flash::image_tag_capture);
    receiver_model.set_modulation(ReceiverModel::Mode::Capture);
    receiver_model.set_sampling_rate(8000000);
    receiver_model.set_baseband_bandwidth(2500000);
    receiver_model.set_lna(24);
    receiver_model.set_vga(20);
    receiver_model.set_rf_amp(false);
    receiver_model.set_target_frequency(freq_hz_);
    baseband::set_sample_rate(2000000, OversampleRate::x4);
    receiver_model.enable();
    baseband::spectrum_streaming_start();

    status_str_ = msg;
    status_err_ = err;
    update_buttons();
    refresh();
}

void TxForgeView::start_tx() {
    const auto blk = radio::tx_block_reason(freq_hz_);
    if (blk != radio::ghost::Block::None) {
        status_err_ = true;
        if (blk == radio::ghost::Block::ProtectedBand) status_str_ = "BLOCKED BY BANDGUARD (ILLEGAL BAND)";
        else if (blk == radio::ghost::Block::DutyTimeout) status_str_ = "BLOCKED: 60s SAFETY COOLDOWN";
        else status_str_ = "SAFE LOCKED -> TAP [ARM?] FIRST!";
        refresh();
        return;
    }

    baseband::spectrum_streaming_stop();
    receiver_model.disable();
    baseband::shutdown();
    fifo_ = nullptr;

    const uint8_t clamped_gain = std::min<uint8_t>(gain_db_, radio::tx_gain_clamp_db());

    if (wave_ == ForgeWave::OOK_24BIT) {
        baseband::run_image(portapack::spi_flash::image_tag_ook);
        ook_data_.frequency = freq_hz_;
        ook_data_.sample_rate = 2280000U;
        ook_data_.symbol_rate = 2857;
        ook_data_.repeat = 6;
        ook_data_.pause_symbol_duration = 24;
        ook_data_.payload.clear();
        ook_data_.payload.reserve(100);
        for (int b = 23; b >= 0; --b) {
            const bool one = ((ook_code_ >> b) & 1u) != 0;
            ook_data_.payload += one ? "1110" : "1000";
        }
        ook_data_.payload += "1000";

        tx_live_ = true;
        start_ook_file_tx(ook_data_);
        if (!radio::tx_active()) {
            enter_rx("TX REFUSED BY INTERLOCK", true);
            return;
        }
    } else {
        baseband::run_image(portapack::spi_flash::image_tag_siggen);
        transmitter_model.set_target_frequency(freq_hz_);
        transmitter_model.set_sampling_rate(1536000);
        transmitter_model.set_baseband_bandwidth(1750000);
        transmitter_model.set_channel_bandwidth(12500);
        transmitter_model.set_tx_gain(clamped_gain);
        transmitter_model.set_rf_amp(false);
        transmitter_model.enable();

        if (!radio::tx_active()) {
            enter_rx("TX REFUSED BY INTERLOCK", true);
            return;
        }

        uint32_t mod = 0;
        if (wave_ == ForgeWave::FM_TONE) mod = 1;
        else if (wave_ == ForgeWave::AM_TONE) mod = 5;
        else if (wave_ == ForgeWave::NOISE_BENCH) mod = 6;

        baseband::set_siggen_tone(tone_hz_);
        baseband::set_siggen_config(12500, (mod << 4), 0);
        tx_live_ = true;
    }

    tx_bursts_++;
    log_tx_event();
    status_err_ = false;
    status_str_ = std::string("SENDING ") + wave_short(wave_) + " LIVE (TAP STOP)";
    update_buttons();
    refresh();
}

void TxForgeView::toggle_arm() {
    if (tx_live_) enter_rx("DISARMED -> TX STOPPED", false);
    if (radio::tx_armed()) {
        radio::tx_disarm();
        status_err_ = false;
        status_str_ = "DISARMED -> SAFE LISTEN ONLY";
    } else if (!radio::tx_flag_present()) {
        status_err_ = true;
        status_str_ = "MISSING /SETTINGS/TX_ARM.FLAG";
    } else {
        radio::tx_arm();
        status_err_ = !radio::tx_armed();
        status_str_ = radio::tx_armed() ? "TX ARMED -> TAP [TX!] TO SEND" : "ARM REFUSED";
    }
    update_buttons();
    refresh();
}

void TxForgeView::log_tx_event() {
    ensure_directory(u"LOGS");
    File f{};
    if (!f.append(u"LOGS/TX_FORGE.CSV").is_valid()) {
        char row[112];
        std::snprintf(row, sizeof(row), "%s,%ld,%u,0x%06lX,%lu\r\n",
                      wave_short(wave_), static_cast<long>(freq_hz_),
                      static_cast<unsigned>(gain_db_),
                      static_cast<unsigned long>(ook_code_ & 0xFFFFFFu),
                      static_cast<unsigned long>(tx_bursts_));
        f.write(row, std::strlen(row));
    }
}

void TxForgeView::on_spectrum(const ChannelSpectrum* sp) {
    if (!sp) return;
    uint8_t mx = 0;
    for (size_t i = 0; i < BAR_CNT; ++i) {
        uint8_t bm = 0;
        const size_t start = 16 + i * 8;
        for (size_t k = 0; k < 8; ++k) {
            const size_t idx = (start + k + 128u) & 255u;
            if (idx <= 2 || idx >= 254) continue;
            if (sp->db[idx] > bm) bm = sp->db[idx];
        }
        if (bm > mx) mx = bm;
        int32_t p = ((static_cast<int32_t>(bm) - 80) * 100) / 155;
        if (p < 5) p = 5;
        if (p > 99) p = 99;
        spec_bars_[i] = static_cast<uint8_t>(p);
    }
    int32_t pct = ((static_cast<int32_t>(mx) - 80) * 100) / 155;
    if (pct < 4) pct = 4;
    if (pct > 99) pct = 99;
    rx_pct_ = static_cast<uint8_t>(pct);
    if (rx_pct_ > rx_peak_) rx_peak_ = rx_pct_;
    refresh();
}

void TxForgeView::update_buttons() {
    btn_wave.set_text(wave_short(wave_));
    char gb[10];
    std::snprintf(gb, sizeof(gb), "%udB", static_cast<unsigned>(gain_db_));
    btn_gain.set_text(gb);
    btn_arm.set_text(radio::tx_armed() ? "SAFE" : "ARM?");
    btn_tx.set_text(tx_live_ ? "STOP" : "TX!");
}

void TxForgeView::refresh() {
    const bool ok = (radio::tx_band_class(freq_hz_) != radio::ghost::Band::Protected);
    canvas.set_state(freq_hz_, kProfiles[prof_idx_].name, wave_,
                     tone_hz_, ook_code_, gain_db_,
                     tx_live_, radio::tx_armed(), ok,
                     rx_pct_, rx_peak_, anim_, tx_bursts_, &spec_bars_,
                     status_str_.c_str(), status_err_);
}

}  // namespace ui::external_app::tx_forge
