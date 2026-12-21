/*
 * ARMED-GHOST-v7 GeoTune Implementation (On-Device US State/County/Town Auto-Tuner)
 */

#include "ui_geo_profile.hpp"
#include "file.hpp"
#include "file_reader.hpp"

#include <memory>
#include <utility>

namespace ui::external_app::geo_profile {

static std::string strip_ws(const std::string& in) {
    size_t a = 0;
    while (a < in.size() && (in[a] == ' ' || in[a] == '\t' || in[a] == '\r' || in[a] == '\n')) ++a;
    size_t b = in.size();
    while (b > a && (in[b - 1] == ' ' || in[b - 1] == '\t' || in[b - 1] == '\r' || in[b - 1] == '\n')) --b;
    return in.substr(a, b - a);
}

static uint64_t parse_u64_val(const std::string& s, uint64_t fallback) {
    if (s.empty()) return fallback;
    uint64_t v = 0;
    bool any = false;
    for (char ch : s) {
        if (ch < '0' || ch > '9') break;
        v = v * 10ULL + static_cast<uint64_t>(ch - '0');
        any = true;
    }
    return any ? v : fallback;
}

static std::string u64_to_str(uint64_t v) {
    if (v == 0) return "0";
    char buf[24];
    size_t pos = 0;
    while (v > 0 && pos < sizeof(buf)) {
        buf[pos++] = static_cast<char>('0' + (v % 10ULL));
        v /= 10ULL;
    }
    std::string out;
    out.reserve(pos);
    while (pos > 0) out.push_back(buf[--pos]);
    return out;
}

static std::string hz_to_mhz_str(uint64_t hz) {
    uint64_t mhz = hz / 1000000ULL;
    uint64_t frac = (hz % 1000000ULL) / 100ULL;  // 4 decimal digits
    std::string f = u64_to_str(frac);
    while (f.size() < 4) f = "0" + f;
    return u64_to_str(mhz) + "." + f + " MHz";
}

static std::vector<std::string> split_pipe(const std::string& line) {
    std::vector<std::string> out;
    size_t start = 0;
    while (true) {
        size_t p = line.find('|', start);
        if (p == std::string::npos) {
            out.push_back(strip_ws(line.substr(start)));
            break;
        }
        out.push_back(strip_ws(line.substr(start, p - start)));
        start = p + 1;
    }
    return out;
}

static std::filesystem::path to_sd_path(const std::string& ascii_path) {
    return std::filesystem::path{ascii_path};
}

// Extract town field and remainder "f=...,m=...,d=..." from "town=X,f=...,m=...,d=..."
static bool parse_town_line(const std::string& line, std::string& out_town, std::string& out_fmd) {
    if (line.size() < 10) return false;
    if (line.compare(0, 5, "town=") != 0) return false;
    size_t comma = line.find(",f=");
    if (comma == std::string::npos) return false;
    out_town = strip_ws(line.substr(5, comma - 5));
    out_fmd = strip_ws(line.substr(comma + 1));
    return !out_town.empty() && !out_fmd.empty();
}

struct IniKV {
    const char* k;
    const char* v;
};

// Preserves all unknown keys in an existing /SETTINGS/<name>.ini while updating tuned keys.
__attribute__((noinline))
static bool patch_ini_keys(const char* ini_path, const IniKV* updates, size_t count) {
    std::vector<std::string> lines;
    uint32_t updated_mask = 0;

    {
        auto rf = std::make_unique<File>();
        auto err = rf->open(to_sd_path(ini_path), true, false);
        if (!err.is_valid()) {
            FileLineReader reader(*rf);
            for (const auto& raw : reader) {
                std::string ln = strip_ws(raw);
                if (ln.empty()) continue;
                size_t eq = ln.find('=');
                if (eq != std::string::npos) {
                    std::string k = ln.substr(0, eq);
                    bool matched = false;
                    for (size_t i = 0; i < count; ++i) {
                        if (k == updates[i].k) {
                            lines.push_back(std::string(updates[i].k) + "=" + updates[i].v);
                            updated_mask |= (1u << i);
                            matched = true;
                            break;
                        }
                    }
                    if (!matched) lines.push_back(ln);
                } else {
                    lines.push_back(ln);
                }
            }
        }
    }

    for (size_t i = 0; i < count; ++i) {
        if ((updated_mask & (1u << i)) == 0) {
            lines.push_back(std::string(updates[i].k) + "=" + updates[i].v);
        }
    }

    auto wf = std::make_unique<File>();
    auto cerr = wf->create(to_sd_path(ini_path));
    if (cerr.is_valid()) return false;
    for (const auto& ln : lines) {
        wf->write_line(ln);
    }
    wf->sync();
    return true;
}

template <size_t N>
static inline bool patch_ini(const char* ini_path, const IniKV (&arr)[N]) {
    return patch_ini_keys(ini_path, arr, N);
}

static size_t count_file_f_lines(const std::string& path) {
    auto f = std::make_unique<File>();
    if (f->open(to_sd_path(path), true, false).is_valid()) return 0;
    size_t n = 0;
    FileLineReader reader(*f);
    for (const auto& raw : reader) {
        std::string ln = strip_ws(raw);
        if (ln.size() > 4 && ln.compare(0, 2, "f=") == 0) ++n;
    }
    return n;
}

GeoProfileView::GeoProfileView(ui::NavigationView& nav) : nav_{nav} {
    add_children({
        &text_active,
        &label_state,
        &field_state,
        &label_county,
        &field_county,
        &label_town,
        &field_town,
        &text_divider,
        &text_noaa,
        &text_disp,
        &text_span,
        &text_chans,
        &button_apply,
        &text_status,
        &button_done,
    });

    text_active.set_style(ui::Theme::getInstance()->fg_cyan);
    text_divider.set_style(ui::Theme::getInstance()->fg_yellow);
    text_status.set_style(ui::Theme::getInstance()->fg_green);

    field_state.on_change = [this](size_t idx, ui::OptionsField::value_t) {
        size_t ct_idx = load_counties_only(idx);
        load_towns_only(idx, ct_idx);
        refresh_preview();
    };

    field_county.on_change = [this](size_t idx, ui::OptionsField::value_t) {
        load_towns_only(field_state.selected_index(), idx);
        refresh_preview();
    };

    field_town.on_change = [this](size_t, ui::OptionsField::value_t) {
        refresh_preview();
    };

    button_apply.on_select = [this](ui::Button&) {
        apply_geo_profile();
    };

    button_done.on_select = [this](ui::Button&) {
        nav_.pop();
    };

    /* Flat sequential init: never nest 4 file-loading stack frames simultaneously */
    read_saved_profile();
    size_t st_idx = load_states_only();
    size_t ct_idx = load_counties_only(st_idx);
    load_towns_only(st_idx, ct_idx);
    refresh_preview();
}

void GeoProfileView::focus() {
    field_state.focus();
}

void GeoProfileView::read_saved_profile() {
    saved_state_.clear();
    saved_county_.clear();
    saved_town_.clear();

    auto f = std::make_unique<File>();
    if (f->open(u"SETTINGS/geo_profile.ini", true, false).is_valid()) {
        text_active.set("ACTIVE: None (pick below)");
        text_active.set_style(ui::Theme::getInstance()->fg_yellow);
        return;
    }
    FileLineReader reader(*f);
    for (const auto& raw : reader) {
        std::string ln = strip_ws(raw);
        size_t eq = ln.find('=');
        if (eq == std::string::npos) continue;
        std::string k = ln.substr(0, eq);
        std::string v = ln.substr(eq + 1);
        if (k == "state") saved_state_ = v;
        else if (k == "county") saved_county_ = v;
        else if (k == "town") saved_town_ = v;
    }
    if (!saved_state_.empty()) {
        std::string hdr = "ACT: " + saved_state_ + "/" + saved_county_ + "/" + saved_town_;
        if (hdr.size() > 28) hdr = hdr.substr(0, 28);
        text_active.set(hdr);
        text_active.set_style(ui::Theme::getInstance()->fg_green);
    }
}

size_t GeoProfileView::load_states_only() {
    states_.clear();
    ui::OptionsField::options_t opts;

    {
    auto f = std::make_unique<File>();
    if (!f->open(u"GEO_RF/STATES.TXT", true, false).is_valid()) {
        FileLineReader reader(*f);
        int32_t idx = 0;
        for (const auto& raw : reader) {
            std::string ln = strip_ws(raw);
            if (ln.empty() || ln[0] == '#') continue;
            auto parts = split_pipe(ln);
            if (parts.size() >= 2) {
                states_.push_back({parts[0], parts[1]});
                std::string lbl = parts[0] + " - " + parts[1];
                if (lbl.size() > 20) lbl = lbl.substr(0, 20);
                opts.push_back({lbl, idx++});
            }
        }
    }
    }

    if (states_.empty()) {
        states_.push_back({"NJ", "New Jersey"});
        opts.push_back({"NJ - New Jersey", 0});
        text_status.set("WARN: /GEO_RF/ missing!");
        text_status.set_style(ui::Theme::getInstance()->fg_red);
    }

    field_state.set_options(std::move(opts));

    size_t target_idx = 0;
    std::string want = saved_state_.empty() ? "NJ" : saved_state_;
    for (size_t i = 0; i < states_.size(); ++i) {
        if (states_[i].code == want) {
            target_idx = i;
            break;
        }
    }
    field_state.set_selected_index(target_idx, false);
    return target_idx;
}

size_t GeoProfileView::load_counties_only(size_t st_idx) {
    counties_.clear();
    ui::OptionsField::options_t opts;
    state_bmin_ = 150000000ULL;
    state_bmax_ = 860000000ULL;

    if (st_idx >= states_.size()) return 0;
    const std::string& st = states_[st_idx].code;

    // Read state band bounds
    {
        auto sf = std::make_unique<File>();
        if (!sf->open(to_sd_path("GEO_RF/" + st + "/STATE.TXT"), true, false).is_valid()) {
            FileLineReader reader(*sf);
            for (const auto& raw : reader) {
                std::string ln = strip_ws(raw);
                if (ln.compare(0, 9, "band_min=") == 0) {
                    state_bmin_ = parse_u64_val(ln.substr(9), state_bmin_);
                } else if (ln.compare(0, 9, "band_max=") == 0) {
                    state_bmax_ = parse_u64_val(ln.substr(9), state_bmax_);
                }
            }
        }
    }

    // Read COUNTIES.TXT
    {
        auto cf = std::make_unique<File>();
        if (!cf->open(to_sd_path("GEO_RF/" + st + "/COUNTIES.TXT"), true, false).is_valid()) {
            FileLineReader reader(*cf);
            int32_t idx = 0;
            for (const auto& raw : reader) {
                std::string ln = strip_ws(raw);
                if (ln.empty() || ln[0] == '#') continue;
                auto p = split_pipe(ln);
                if (p.size() >= 6) {
                    CountyRec rec;
                    rec.key = p[0];
                    rec.name = p[1];
                    rec.noaa_hz = parse_u64_val(p[2], 162550000ULL);
                    rec.disp_hz = parse_u64_val(p[3], 155475000ULL);
                    rec.glass_min = parse_u64_val(p[4], state_bmin_);
                    rec.glass_max = parse_u64_val(p[5], state_bmax_);
                    std::string lbl = rec.name;
                    if (lbl.size() > 20) lbl = lbl.substr(0, 20);
                    counties_.push_back(std::move(rec));
                    opts.push_back({lbl, idx++});
                }
            }
        }
    }

    if (counties_.empty()) {
        CountyRec fb{"ALL", "Statewide", 162550000ULL, 155475000ULL, state_bmin_, state_bmax_};
        counties_.push_back(fb);
        opts.push_back({"Statewide", 0});
    }

    field_county.set_options(std::move(opts));

    size_t target_idx = 0;
    if (st == saved_state_ && !saved_county_.empty()) {
        for (size_t i = 0; i < counties_.size(); ++i) {
            if (counties_[i].key == saved_county_) {
                target_idx = i;
                break;
            }
        }
    }
    field_county.set_selected_index(target_idx, false);
    return target_idx;
}

void GeoProfileView::load_towns_only(size_t st_idx, size_t ct_idx) {
    towns_.clear();
    towns_.push_back("ALL COUNTY");
    ui::OptionsField::options_t opts;
    opts.push_back({"ALL COUNTY", 0});

    if (st_idx < states_.size() && ct_idx < counties_.size()) {
        std::string path = "GEO_RF/" + states_[st_idx].code + "/" + counties_[ct_idx].key + ".TXT";
        auto tf = std::make_unique<File>();
        if (!tf->open(to_sd_path(path), true, false).is_valid()) {
            FileLineReader reader(*tf);
            int32_t idx = 1;
            for (const auto& raw : reader) {
                std::string town, fmd;
                if (!parse_town_line(strip_ws(raw), town, fmd)) continue;
                if (town == "ALL") continue;
                bool exists = false;
                for (const auto& t : towns_) {
                    if (t == town) {
                        exists = true;
                        break;
                    }
                }
                if (!exists) {
                    towns_.push_back(town);
                    std::string lbl = town.size() > 20 ? town.substr(0, 20) : town;
                    opts.push_back({lbl, idx++});
                }
            }
        }
    }

    field_town.set_options(std::move(opts));

    size_t target_idx = 0;
    if (st_idx < states_.size() && ct_idx < counties_.size() &&
        states_[st_idx].code == saved_state_ &&
        counties_[ct_idx].key == saved_county_ &&
        !saved_town_.empty()) {
        for (size_t i = 0; i < towns_.size(); ++i) {
            if (towns_[i] == saved_town_) {
                target_idx = i;
                break;
            }
        }
    }
    field_town.set_selected_index(target_idx, false);
}

void GeoProfileView::refresh_preview() {
    size_t st_i = field_state.selected_index();
    size_t ct_i = field_county.selected_index();
    size_t tw_i = field_town.selected_index();
    if (st_i >= states_.size() || ct_i >= counties_.size() || tw_i >= towns_.size()) return;

    const auto& st = states_[st_i];
    const auto& ct = counties_[ct_i];
    const std::string& tw = towns_[tw_i];

    // Count channels that will be merged into GEO_ACTIVE.TXT
    size_t local_cnt = 0;
    {
        auto tf = std::make_unique<File>();
        std::string cpath = "GEO_RF/" + st.code + "/" + ct.key + ".TXT";
        if (!tf->open(to_sd_path(cpath), true, false).is_valid()) {
            FileLineReader reader(*tf);
            for (const auto& raw : reader) {
                std::string town, fmd;
                if (!parse_town_line(strip_ws(raw), town, fmd)) continue;
                if (tw == "ALL COUNTY" || town == "ALL" || town == tw) ++local_cnt;
            }
        }
    }
    size_t state_cnt = count_file_f_lines("GEO_RF/" + st.code + "/STATE.TXT");
    size_t common_cnt = count_file_f_lines("GEO_RF/US_COMMON.TXT");
    preview_count_ = local_cnt + state_cnt + common_cnt;

    text_noaa.set("NOAA : " + hz_to_mhz_str(ct.noaa_hz));
    text_disp.set("Disp : " + hz_to_mhz_str(ct.disp_hz));
    text_span.set("Span : " + u64_to_str(ct.glass_min / 1000000ULL) + "-" +
                  u64_to_str(ct.glass_max / 1000000ULL) + " MHz");
    text_chans.set("List : GEO_ACTIVE (" + u64_to_str(preview_count_) + " ch)");
}

void GeoProfileView::apply_geo_profile() {
    size_t st_i = field_state.selected_index();
    size_t ct_i = field_county.selected_index();
    size_t tw_i = field_town.selected_index();
    if (st_i >= states_.size() || ct_i >= counties_.size() || tw_i >= towns_.size()) return;

    const auto& st = states_[st_i];
    const auto& ct = counties_[ct_i];
    const std::string& tw = towns_[tw_i];

    f_mkdir(reinterpret_cast<const TCHAR*>(u"/FREQMAN"));
    f_mkdir(reinterpret_cast<const TCHAR*>(u"/SETTINGS"));

    // 1. Build /FREQMAN/GEO_ACTIVE.TXT (Town -> County ALL -> State -> US Common)
    size_t written = 0;
    {
        auto out = std::make_unique<File>();
        if (out->create(u"FREQMAN/GEO_ACTIVE.TXT").is_valid()) {
            text_status.set("ERR: SD write FREQMAN fail");
            text_status.set_style(ui::Theme::getInstance()->fg_red);
            return;
        }

        std::string cpath = "GEO_RF/" + st.code + "/" + ct.key + ".TXT";

        // Pass 1a: specific town entries first (highest scan priority!)
        if (tw != "ALL COUNTY") {
            auto tf = std::make_unique<File>();
            if (!tf->open(to_sd_path(cpath), true, false).is_valid()) {
                FileLineReader reader(*tf);
                for (const auto& raw : reader) {
                    std::string town, fmd;
                    if (parse_town_line(strip_ws(raw), town, fmd) && town == tw) {
                        out->write_line(fmd);
                        ++written;
                    }
                }
            }
        }

        // Pass 1b: county-wide ALL entries (or all entries if ALL COUNTY)
        {
            auto tf = std::make_unique<File>();
            if (!tf->open(to_sd_path(cpath), true, false).is_valid()) {
                FileLineReader reader(*tf);
                for (const auto& raw : reader) {
                    std::string town, fmd;
                    if (!parse_town_line(strip_ws(raw), town, fmd)) continue;
                    if (tw == "ALL COUNTY" || town == "ALL") {
                        out->write_line(fmd);
                        ++written;
                    }
                }
            }
        }

        // Pass 2: statewide channels
        {
            auto sf = std::make_unique<File>();
            if (!sf->open(to_sd_path("GEO_RF/" + st.code + "/STATE.TXT"), true, false).is_valid()) {
                FileLineReader reader(*sf);
                for (const auto& raw : reader) {
                    std::string ln = strip_ws(raw);
                    if (ln.size() > 4 && ln.compare(0, 2, "f=") == 0) {
                        out->write_line(ln);
                        ++written;
                    }
                }
            }
        }

        // Pass 3: US nationwide common channels (interop, FRS/GMRS, MURS, ISM, RFID/NFC)
        {
            auto uf = std::make_unique<File>();
            if (!uf->open(u"GEO_RF/US_COMMON.TXT", true, false).is_valid()) {
                FileLineReader reader(*uf);
                for (const auto& raw : reader) {
                    std::string ln = strip_ws(raw);
                    if (ln.size() > 4 && ln.compare(0, 2, "f=") == 0) {
                        out->write_line(ln);
                        ++written;
                    }
                }
            }
        }
        out->sync();
    }

    // 2. Write /SETTINGS/geo_profile.ini
    const std::string s_noaa = u64_to_str(ct.noaa_hz);
    const std::string s_disp = u64_to_str(ct.disp_hz);
    const std::string s_bmin = u64_to_str(ct.glass_min);
    const std::string s_bmax = u64_to_str(ct.glass_max);
    const std::string s_gmid = u64_to_str((ct.glass_min + ct.glass_max) / 2ULL);

    {
        const IniKV kv[] = {
            {"state", st.code.c_str()},
            {"county", ct.key.c_str()},
            {"county_name", ct.name.c_str()},
            {"town", tw.c_str()},
            {"noaa_hz", s_noaa.c_str()},
            {"dispatch_hz", s_disp.c_str()},
            {"band_min", s_bmin.c_str()},
            {"band_max", s_bmax.c_str()},
        };
        patch_ini("SETTINGS/geo_profile.ini", kv);
    }

    // 3. Auto-tune all major Mayhem app INI profiles (key-preserving!)
    {
        const IniKV kv[] = {
            {"input_file", "GEO_ACTIVE"},
            {"output_file", "RECON_RESULTS"},
            {"range_min", s_bmin.c_str()},
            {"range_max", s_bmax.c_str()},
            {"squelch_level", "-45"},
        };
        patch_ini("SETTINGS/recon.ini", kv);
    }
    {
        const IniKV kv[] = {
            {"file", "GEO_ACTIVE"},
            {"rx_frequency", s_disp.c_str()},
            {"range_min", s_bmin.c_str()},
            {"range_max", s_bmax.c_str()},
            {"step", "12500"},
            {"lna", "32"},
            {"vga", "32"},
            {"rx_amp", "1"},
            {"modulation", "1"},
        };
        patch_ini("SETTINGS/rx_scanner.ini", kv);
    }
    {
        const IniKV kv[] = {
            {"rx_frequency", s_noaa.c_str()},
            {"modulation", "1"},
            {"step", "12500"},
            {"squelch", "40"},
            {"lna", "32"},
            {"vga", "32"},
            {"rx_amp", "0"},
        };
        patch_ini("SETTINGS/rx_audio.ini", kv);
    }
    {
        const IniKV kv[] = {
            {"min", s_bmin.c_str()},
            {"max", s_bmax.c_str()},
            {"rx_frequency", s_gmid.c_str()},
        };
        patch_ini("SETTINGS/rx_glass.ini", kv);
    }
    {
        static const IniKV kv[] = {
            {"rx_frequency", "1090000000"},
            {"lna", "40"},
            {"vga", "32"},
            {"rx_amp", "1"},
        };
        patch_ini("SETTINGS/rx_adsb.ini", kv);
    }
    {
        static const IniKV kv[] = {
            {"rx_frequency", "315000000"},
            {"pressure_unit", "0"},
            {"temp_unit", "1"},
            {"rx_amp", "1"},
        };
        patch_ini("SETTINGS/rx_tpms.ini", kv);
    }
    {
        static const IniKV kv[] = {
            {"rx_frequency", "315000000"},
            {"log", "1"},
            {"rx_amp", "1"},
        };
        patch_ini("SETTINGS/rx_subghzd.ini", kv);
    }
    {
        static const IniKV kv[] = {
            {"rx_frequency", "2402000000"},
            {"name", "1"},
            {"log", "1"},
        };
        patch_ini("SETTINGS/rx_ble.ini", kv);
    }
    {
        static const IniKV kv[] = {
            {"rx_frequency", "315000000"},
            {"lna", "32"},
            {"vga", "32"},
            {"rx_amp", "0"},
        };
        patch_ini("SETTINGS/rx_capture.ini", kv);
    }
    {
        static const IniKV kv[] = {
            {"tx_frequency", "315000000"},
            {"tx_gain", "20"},
            {"tx_amp", "0"},
        };
        patch_ini("SETTINGS/tx_replay.ini", kv);
    }
    {
        static const IniKV kv[] = {
            {"options_region_id", "1"},
            {"aprs_rx_freq", "144390000"},
            {"rx_frequency", "144390000"},
        };
        patch_ini("SETTINGS/rx_aprs.ini", kv);
    }
    {
        static const IniKV kv[] = {
            {"rx_frequency", "131550000"},
            {"log", "1"},
        };
        patch_ini("SETTINGS/rx_acars.ini", kv);
    }

    saved_state_ = st.code;
    saved_county_ = ct.key;
    saved_town_ = tw;

    std::string hdr = "ACT: " + st.code + "/" + ct.key + "/" + tw;
    if (hdr.size() > 28) hdr = hdr.substr(0, 28);
    text_active.set(hdr);
    text_active.set_style(ui::Theme::getInstance()->fg_green);

    std::string okmsg = "TUNED: " + st.code + "/" + ct.key + " (" + u64_to_str(written) + " ch)";
    if (okmsg.size() > 29) okmsg = okmsg.substr(0, 29);
    text_status.set(okmsg);
    text_status.set_style(ui::Theme::getInstance()->fg_green);
}

}  // namespace ui::external_app::geo_profile
