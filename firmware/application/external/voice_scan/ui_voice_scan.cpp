#include "ui_voice_scan.hpp"

#include "audio.hpp"
#include "portapack.hpp"
#include "string_format.hpp"
#include "ui_font_fixed_5x8.hpp"
#include "ui_font_fixed_8x16.hpp"

#include <cstdio>

using namespace portapack;
using namespace ui;

namespace ui::external_app::voice_scan {

static constexpr const char* kGroupNames[6] = {
    "RETAIL / SECURITY",
    "WALKIE-TALKIES",
    "NOAA WEATHER",
    "MARINE / BOATS",
    "AIRPORT ATC (AM)",
    "HAM / EMERGENCY",
};

static constexpr VoiceCh kCh[] = {
    // Group 0: Retail / Security / Hotel Business & MURS
    {151820000LL, 0, false, "MURS Ch 1",    "Security / Store / Site"},
    {151880000LL, 0, false, "MURS Ch 2",    "Security / Construction"},
    {151940000LL, 0, false, "MURS Ch 3",    "Security / Event Staff"},
    {154570000LL, 0, false, "MURS 4 Blue",  "Walmart / Retail Staff"},
    {154600000LL, 0, false, "MURS 5 Green", "Retail / Warehouse Ops"},
    {464500000LL, 0, false, "Brown Dot",    "Hotel / Venue Security"},
    {464550000LL, 0, false, "Yellow Dot",   "Business / Mall Ops"},
    {467850000LL, 0, false, "Silver Star",  "Retail / Store Comms"},
    {467875000LL, 0, false, "Gold Star",    "Hotel / Restaurant Ops"},
    {467900000LL, 0, false, "Red Star",     "Store / Security Guard"},
    {467925000LL, 0, false, "Blue Star",    "Retail / Event Crew"},
    // Group 1: FRS / GMRS Walkie-Talkies
    {462562500LL, 1, false, "FRS/GMRS Ch1", "Family Walkie-Talkie"},
    {462587500LL, 1, false, "FRS/GMRS Ch2", "Family Walkie-Talkie"},
    {462612500LL, 1, false, "FRS/GMRS Ch3", "Family Walkie-Talkie"},
    {462637500LL, 1, false, "FRS/GMRS Ch4", "Family Walkie-Talkie"},
    {462662500LL, 1, false, "FRS/GMRS Ch5", "Family Walkie-Talkie"},
    {462687500LL, 1, false, "FRS/GMRS Ch6", "Family Walkie-Talkie"},
    {462712500LL, 1, false, "FRS/GMRS Ch7", "Family Walkie-Talkie"},
    {462550000LL, 1, false, "GMRS Ch 15",   "High-Power Walkie"},
    {462675000LL, 1, false, "GMRS Ch 20",   "GMRS Calling / Travel"},
    {462725000LL, 1, false, "GMRS Ch 22",   "High-Power Walkie"},
    // Group 2: All 7 Nationwide NOAA Weather
    {162400000LL, 2, false, "NOAA WX-1",    "24/7 Local Weather"},
    {162425000LL, 2, false, "NOAA WX-2",    "24/7 Local Weather"},
    {162450000LL, 2, false, "NOAA WX-3",    "24/7 Local Weather"},
    {162475000LL, 2, false, "NOAA WX-4",    "24/7 Local Weather"},
    {162500000LL, 2, false, "NOAA WX-5",    "24/7 Local Weather"},
    {162525000LL, 2, false, "NOAA WX-6",    "24/7 Local Weather"},
    {162550000LL, 2, false, "NOAA WX-7",    "24/7 Local Weather"},
    // Group 3: Marine VHF
    {156800000LL, 3, false, "Marine Ch 16", "Coast Guard Distress"},
    {156450000LL, 3, false, "Marine Ch 09", "Boater Calling"},
    {156650000LL, 3, false, "Marine Ch 13", "Bridge-to-Bridge Ship"},
    {157100000LL, 3, false, "Marine Ch22A", "Coast Guard Broadcast"},
    {156425000LL, 3, false, "Marine Ch 68", "Boats / Fishing Chat"},
    {156625000LL, 3, false, "Marine Ch 72", "Ship-to-Ship Chat"},
    // Group 4: Airport / Aviation AM
    {121500000LL, 4, true,  "Air Guard AM", "Aviation Emergency"},
    {122800000LL, 4, true,  "UNICOM 122.8", "Small Airport Traffic"},
    {122750000LL, 4, true,  "Air-to-Air",   "Private Pilots Chat"},
    {122900000LL, 4, true,  "MULTICOM",     "Airport / Heliport"},
    {123025000LL, 4, true,  "Heli Traffic", "Helicopter Common AM"},
    // Group 5: Ham / Emergency Simplex
    {146520000LL, 5, false, "2m Calling",   "Ham Radio 146.52 MHz"},
    {146550000LL, 5, false, "2m Simplex",   "Local Ham Voice"},
    {446000000LL, 5, false, "70cm Calling", "UHF Ham 446.00 MHz"},
    {223500000LL, 5, false, "1.25m Call",   "Ham 223.50 MHz"},
};
static constexpr size_t NUM_CH = sizeof(kCh) / sizeof(kCh[0]);

void VoiceHudCanvas::set_state(const VoiceCh* ch, uint8_t grp, uint8_t sig_pct, uint8_t sq,
                               bool scanning, bool voice_open, size_t pos, size_t total, uint8_t anim) {
    ch_ = ch; grp_ = grp; sig_pct_ = sig_pct; sq_ = sq;
    scanning_ = scanning; voice_open_ = voice_open; pos_ = pos; total_ = total; anim_ = anim;
    set_dirty();
}

void VoiceHudCanvas::paint(Painter& painter) {
    const auto r = screen_rect();
    const Color bg{10, 10, 12};
    const Color gold{92, 212, 255};
    const Color amber{232, 128, 0};
    const Color grn{0, 224, 128};

    painter.fill_rectangle(r, bg);
    painter.draw_rectangle(r, amber);

    // Top banner
    Color hdr_bg = voice_open_ ? Color{12, 54, 28} : Color{10, 24, 54};
    painter.fill_rectangle({r.left() + 1, r.top() + 1, r.width() - 2, 22}, hdr_bg);
    painter.draw_string({static_cast<Coord>(r.left() + 8), static_cast<Coord>(r.top() + 7)},
                        ui::font::fixed_5x8, voice_open_ ? grn : gold, hdr_bg,
                        voice_open_ ? "VOICE ACTIVE - LISTENING LIVE!" : (scanning_ ? "SCANNING FOR LIVE VOICES..." : "CHANNEL HELD (MANUAL)"));

    // Group Card
    char gbuf[38];
    std::snprintf(gbuf, sizeof(gbuf), "GROUP: %-18s %u/%u",
                  kGroupNames[grp_ % 6], static_cast<unsigned>(pos_ + 1), static_cast<unsigned>(total_));
    painter.draw_string({static_cast<Coord>(r.left() + 8), static_cast<Coord>(r.top() + 30)},
                        ui::font::fixed_5x8, Color::cyan(), bg, gbuf);

    if (ch_) {
        // Big Channel Name Box
        painter.fill_rectangle({r.left() + 8, r.top() + 46, r.width() - 16, 66}, Color{18, 18, 22});
        painter.draw_rectangle({r.left() + 8, r.top() + 46, r.width() - 16, 66}, voice_open_ ? grn : amber);

        painter.draw_string({static_cast<Coord>(r.left() + 16), static_cast<Coord>(r.top() + 54)},
                            ui::font::fixed_8x16, gold, Color{18, 18, 22}, ch_->name);
        painter.draw_string({static_cast<Coord>(r.left() + 16), static_cast<Coord>(r.top() + 76)},
                            ui::font::fixed_5x8, Color::white(), Color{18, 18, 22}, ch_->desc);

        const uint32_t mhz = static_cast<uint32_t>(ch_->freq_hz / 1000000LL);
        const uint32_t khz = static_cast<uint32_t>((ch_->freq_hz % 1000000LL) / 1000LL);
        char fbuf[32];
        std::snprintf(fbuf, sizeof(fbuf), "%lu.%03lu MHz  [%s]",
                      static_cast<unsigned long>(mhz), static_cast<unsigned long>(khz),
                      ch_->is_am ? "AM VOICE" : "FM VOICE");
        painter.draw_string({static_cast<Coord>(r.left() + 16), static_cast<Coord>(r.top() + 92)},
                            ui::font::fixed_5x8, Color::cyan(), Color{18, 18, 22}, fbuf);
    }

    // Live Signal Meter + Squelch Gate Marker
    painter.draw_string({static_cast<Coord>(r.left() + 8), static_cast<Coord>(r.top() + 124)},
                        ui::font::fixed_5x8, gold, bg, "VOICE SIGNAL STRENGTH:");
    char sbuf[16];
    std::snprintf(sbuf, sizeof(sbuf), "%u%%  SQ:%u%%", static_cast<unsigned>(sig_pct_), static_cast<unsigned>(sq_));
    painter.draw_string({static_cast<Coord>(r.left() + 150), static_cast<Coord>(r.top() + 124)},
                        ui::font::fixed_5x8, voice_open_ ? grn : Color::light_grey(), bg, sbuf);

    // 3D Segmented Signal Bar (28 crisp LED segments)
    const int16_t bx = static_cast<int16_t>(r.left() + 8);
    constexpr int16_t bw = 224;
    constexpr int16_t segs = 28;
    const int16_t lit = static_cast<int16_t>((sig_pct_ * segs + 50) / 100);
    for (int16_t s = 0; s < segs; ++s) {
        const int16_t sx = static_cast<int16_t>(bx + s * 8);
        if (s < lit) {
            Color c = voice_open_ ? grn : ((s > 20) ? Color{255, 64, 48} : amber);
            painter.fill_rectangle({sx, static_cast<Coord>(r.top() + 136), 6, 16}, c);
            painter.fill_rectangle({sx, static_cast<Coord>(r.top() + 136), 6, 2}, Color{180, 236, 255});
        } else {
            painter.fill_rectangle({sx, static_cast<Coord>(r.top() + 136), 6, 16}, Color{24, 24, 30});
        }
    }
    const int16_t sqx = static_cast<int16_t>(bx + (sq_ * (bw - 2)) / 100);
    painter.fill_rectangle({sqx, static_cast<Coord>(r.top() + 133), 2, 22}, gold);

    // Live 18-Bar Animated Voice Equalizer / Scanning Wave Visualizer
    painter.fill_rectangle({r.left() + 8, r.top() + 162, 224, 44}, Color{14, 15, 18});
    painter.draw_rectangle({r.left() + 8, r.top() + 162, 224, 44}, Color{20, 52, 116});
    static constexpr uint8_t kWave[16] = {4, 7, 11, 14, 16, 13, 9, 6, 8, 12, 15, 11, 7, 5, 9, 6};
    for (int16_t b = 0; b < 18; ++b) {
        uint8_t wv = kWave[(b + anim_) & 15];
        int16_t h = voice_open_ ? static_cast<int16_t>(8 + (wv * sig_pct_) / 48)
                                : static_cast<int16_t>(3 + (wv >> 2));
        if (h > 36) h = 36;
        const int16_t ex = static_cast<int16_t>(r.left() + 14 + b * 12);
        const int16_t ey = static_cast<int16_t>(r.top() + 202 - h);
        Color ec = voice_open_ ? ((h > 24) ? gold : grn) : Color{28, 102, 208};
        painter.fill_rectangle({ex, ey, 8, h}, ec);
        painter.fill_rectangle({ex, ey, 8, 2}, voice_open_ ? Color::white() : gold);
    }

    // Concise Footer
    painter.draw_string({static_cast<Coord>(r.left() + 8), static_cast<Coord>(r.top() + 214)},
                        ui::font::fixed_5x8, grn, bg, "[L][SAFE] PASSIVE VOICE SCANNER");
    painter.draw_string({static_cast<Coord>(r.left() + 8), static_cast<Coord>(r.top() + 228)},
                        ui::font::fixed_5x8, amber, bg, "GROUP=Band | Wheel=Step | SQ+/-=Gate");
}

VoiceScanView::VoiceScanView(NavigationView& nav) : nav_{nav} {
    add_children({&hud, &btn_band, &btn_scan, &btn_skip, &btn_sqd, &btn_squ});

    btn_band.on_select = [this](Button&) { select_group(static_cast<uint8_t>((group_ + 1u) % 6u)); };
    btn_scan.on_select = [this](Button&) {
        scanning_ = !scanning_;
        btn_scan.set_text(scanning_ ? "HOLD" : "SCAN");
        hud.set_state(&kCh[grp_indices_[pos_]], group_, sig_pct_, squelch_, scanning_, voice_open_, pos_, grp_count_, ++anim_step_);
    };
    btn_skip.on_select = [this](Button&) { step_next(1); };
    btn_sqd.on_select = [this](Button&) {
        squelch_ = (squelch_ > 10) ? static_cast<uint8_t>(squelch_ - 5) : 5;
        if (cur_am_) receiver_model.set_am_squelch_level(squelch_);
        else receiver_model.set_squelch_level(squelch_);
        hud.set_state(&kCh[grp_indices_[pos_]], group_, sig_pct_, squelch_, scanning_, voice_open_, pos_, grp_count_, ++anim_step_);
    };
    btn_squ.on_select = [this](Button&) {
        squelch_ = (squelch_ < 85) ? static_cast<uint8_t>(squelch_ + 5) : 90;
        if (cur_am_) receiver_model.set_am_squelch_level(squelch_);
        else receiver_model.set_squelch_level(squelch_);
        hud.set_state(&kCh[grp_indices_[pos_]], group_, sig_pct_, squelch_, scanning_, voice_open_, pos_, grp_count_, ++anim_step_);
    };

    audio::set_rate(audio::Rate::Hz_24000);
    audio::output::start();
    select_group(0);
}

VoiceScanView::~VoiceScanView() {
    audio::output::stop();
    receiver_model.disable();
    baseband::shutdown();
}

void VoiceScanView::focus() { btn_band.focus(); }

bool VoiceScanView::on_encoder(const EncoderEvent delta) {
    step_next(delta > 0 ? 1 : -1);
    return true;
}

void VoiceScanView::ensure_bb(bool want_am) {
    if (bb_loaded_ && cur_am_ == want_am) return;
    if (bb_loaded_) {
        receiver_model.disable();
        baseband::shutdown();
    }
    baseband::run_image(want_am ? portapack::spi_flash::image_tag_am_audio
                                : portapack::spi_flash::image_tag_nfm_audio);
    receiver_model.set_modulation(want_am ? ReceiverModel::Mode::AMAudio
                                          : ReceiverModel::Mode::NarrowbandFMAudio);
    receiver_model.set_hidden_offset(0);
    receiver_model.set_sampling_rate(3072000);
    receiver_model.set_baseband_bandwidth(1750000);
    receiver_model.set_lna(32);
    receiver_model.set_vga(28);
    receiver_model.set_rf_amp(false);
    if (want_am) {
        receiver_model.set_am_configuration(0, AMConfigureMessage::Zoom_waterfall::ZOOM_x_1);
        receiver_model.set_am_squelch_level(squelch_);
    } else {
        receiver_model.set_nbfm_configuration(0);
        receiver_model.set_squelch_level(squelch_);
    }
    receiver_model.enable();
    baseband::set_audio_ddc_frequency(0);
    audio::output::unmute();
    cur_am_ = want_am;
    bb_loaded_ = true;
}

void VoiceScanView::select_group(uint8_t g) {
    group_ = g % 6u;
    grp_count_ = 0;
    for (size_t i = 0; i < NUM_CH && grp_count_ < 16; ++i) {
        if (kCh[i].group == group_) grp_indices_[grp_count_++] = i;
    }
    pos_ = 0;
    tune_current();
}

void VoiceScanView::tune_current() {
    if (grp_count_ == 0) return;
    const auto& c = kCh[grp_indices_[pos_]];
    ensure_bb(c.is_am);
    receiver_model.set_target_frequency(c.freq_hz);
    voice_open_ = false;
    hold_ticks_ = 0;
    hud.set_state(&c, group_, sig_pct_, squelch_, scanning_, voice_open_, pos_, grp_count_);
}

void VoiceScanView::step_next(int dir) {
    if (grp_count_ == 0) return;
    if (dir > 0) pos_ = (pos_ + 1) % grp_count_;
    else pos_ = (pos_ == 0) ? (grp_count_ - 1) : (pos_ - 1);
    tune_current();
}

void VoiceScanView::on_stats(const ChannelStatistics& st) {
    // ChannelStatistics max_db typically ranges -120..0 dB
    int32_t pct = (st.max_db + 100) * 100 / 80;
    if (pct < 2) pct = 2;
    if (pct > 99) pct = 99;
    sig_pct_ = static_cast<uint8_t>(pct);

    if (sig_pct_ >= squelch_) {
        voice_open_ = true;
        hold_ticks_ = 12;  // Hold ~2.4s after voice stops before resuming scan
    }
    hud.set_state(&kCh[grp_indices_[pos_]], group_, sig_pct_, squelch_, scanning_, voice_open_, pos_, grp_count_, ++anim_step_);
}

void VoiceScanView::on_tick() {
    if (!scanning_) return;
    if (hold_ticks_ > 0) {
        hold_ticks_--;
        if (hold_ticks_ == 0) voice_open_ = false;
        return;
    }
    step_next(1);
}

}  // namespace ui::external_app::voice_scan
