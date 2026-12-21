/*
 * ARMED-GHOST-v7 FoxMap Implementation (Zero-libm Q12 Trig + Least-Squares Triangulation)
 */
#include "ui_rf_map.hpp"
#include "file.hpp"
#include "file_path.hpp"
#include "theme.hpp"
#include <memory>

namespace ui::external_app::rf_map {

// Q12 sin lookup for 0..90 deg (4096 = 1.0)
static const int16_t SIN_Q12[91] = {
       0,   71,  143,  214,  286,  357,  428,  499,  570,  641,
     711,  782,  852,  922,  991, 1060, 1129, 1197, 1265, 1333,
    1401, 1468, 1534, 1600, 1666, 1731, 1796, 1860, 1923, 1986,
    2048, 2109, 2170, 2230, 2290, 2349, 2408, 2465, 2522, 2578,
    2633, 2687, 2741, 2793, 2845, 2896, 2946, 2995, 3044, 3091,
    3138, 3183, 3228, 3271, 3314, 3355, 3396, 3435, 3474, 3511,
    3547, 3582, 3616, 3649, 3681, 3711, 3741, 3769, 3796, 3822,
    3847, 3870, 3893, 3914, 3934, 3953, 3970, 3987, 4002, 4016,
    4029, 4040, 4050, 4059, 4067, 4073, 4079, 4083, 4087, 4089,
    4096
};

static int32_t sin_deg_q12(int32_t deg) {
    deg %= 360;
    if (deg < 0) deg += 360;
    if (deg <= 90) return SIN_Q12[deg];
    if (deg <= 180) return SIN_Q12[180 - deg];
    if (deg <= 270) return -SIN_Q12[deg - 180];
    return -SIN_Q12[360 - deg];
}

static int32_t cos_deg_q12(int32_t deg) {
    return sin_deg_q12(deg + 90);
}

static std::string i32_str(int32_t v) {
    if (v == 0) return "0";
    bool neg = v < 0;
    uint32_t u = neg ? static_cast<uint32_t>(-v) : static_cast<uint32_t>(v);
    char b[16];
    size_t n = 0;
    while (u > 0 && n < sizeof(b)) {
        b[n++] = static_cast<char>('0' + (u % 10u));
        u /= 10u;
    }
    std::string s;
    if (neg) s.push_back('-');
    while (n > 0) s.push_back(b[--n]);
    return s;
}

static void draw_line(ui::Painter& p, int x0, int y0, int x1, int y1, ui::Color col, ui::Rect clip) {
    int dx = (x1 > x0) ? (x1 - x0) : (x0 - x1);
    int dy = (y1 > y0) ? (y1 - y0) : (y0 - y1);
    int sx = (x0 < x1) ? 1 : -1;
    int sy = (y0 < y1) ? 1 : -1;
    int err = dx - dy;
    for (int step = 0; step < 300; ++step) {
        if (x0 >= clip.left() && x0 < clip.right() && y0 >= clip.top() && y0 < clip.bottom()) {
            p.fill_rectangle({x0, y0, 1, 1}, col);
        }
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 > -dy) { err -= dy; x0 += sx; }
        if (e2 < dx)  { err += dx; y0 += sy; }
    }
}

void TacticalMapCanvas::set_data(size_t count, const std::array<BearingFix, MAX_FIXES>& fixes,
                                 bool solved, int16_t est_x, int16_t est_y) {
    count_ = count;
    fixes_ = fixes;
    solved_ = solved;
    est_x_ = est_x;
    est_y_ = est_y;
    set_dirty();
}

void TacticalMapCanvas::paint(ui::Painter& painter) {
    const auto r = screen_rect();
    painter.fill_rectangle(r, ui::Color(4, 12, 10));
    painter.draw_rectangle(r, ui::Color(0, 140, 120));

    const int cx = r.left() + r.width() / 2;
    const int cy = r.top() + r.height() / 2;
    const ui::Color grid_c(0, 48, 36);

    // Tactical grid lines (-60, -30, 0, +30, +60)
    for (int g = -60; g <= 60; g += 30) {
        int gx = cx + (g * (r.width() / 2 - 8)) / 80;
        int gy = cy - (g * (r.height() / 2 - 8)) / 80;
        painter.draw_vline({gx, r.top() + 1}, r.height() - 2, (g == 0) ? ui::Color(0, 90, 60) : grid_c);
        painter.draw_hline({r.left() + 1, gy}, r.width() - 2, (g == 0) ? ui::Color(0, 90, 60) : grid_c);
    }

    auto to_px_x = [&](int32_t x) -> int { return cx + static_cast<int>((x * (r.width() / 2 - 8)) / 80); };
    auto to_px_y = [&](int32_t y) -> int { return cy - static_cast<int>((y * (r.height() / 2 - 8)) / 80); };

    // Draw bearing rays & observer markers
    for (size_t i = 0; i < count_; ++i) {
        int sx = to_px_x(fixes_[i].x);
        int sy = to_px_y(fixes_[i].y);
        // Compass: 0=North (+y), 90=East (+x) -> dx = sin(brg), dy = cos(brg)
        int32_t dx_u = (sin_deg_q12(fixes_[i].brg) * 160) >> 12;
        int32_t dy_u = (cos_deg_q12(fixes_[i].brg) * 160) >> 12;
        int ex = to_px_x(fixes_[i].x + dx_u);
        int ey = to_px_y(fixes_[i].y + dy_u);
        draw_line(painter, sx, sy, ex, ey, ui::Color(0, 210, 255), r);
        painter.fill_rectangle({sx - 2, sy - 2, 5, 5}, ui::Color::green());
    }

    // Draw triangulated emitter intersection X-mark
    if (solved_) {
        int tx = to_px_x(est_x_);
        int ty = to_px_y(est_y_);
        if (tx >= r.left() + 5 && tx < r.right() - 5 && ty >= r.top() + 5 && ty < r.bottom() - 5) {
            draw_line(painter, tx - 5, ty - 5, tx + 5, ty + 5, ui::Color::red(), r);
            draw_line(painter, tx - 5, ty + 5, tx + 5, ty - 5, ui::Color::red(), r);
            painter.fill_rectangle({tx - 1, ty - 1, 3, 3}, ui::Color::yellow());
        }
    }
}

RfMapView::RfMapView(ui::NavigationView& nav) : nav_{nav} {
    add_children({&map_, &txt_est, &txt_fix, &lbl_x, &nf_x, &lbl_y, &nf_y,
                  &lbl_b, &nf_b, &lbl_d, &nf_d, &btn_add, &btn_demo, &btn_save, &btn_clr, &txt_stat});

    txt_est.set_style(ui::Theme::getInstance()->fg_yellow);
    txt_fix.set_style(ui::Theme::getInstance()->fg_cyan);
    txt_stat.set_style(ui::Theme::getInstance()->fg_green);

    nf_x.set_value(-40);
    nf_y.set_value(-30);
    nf_b.set_value(45);
    nf_d.set_value(-52);

    btn_add.on_select  = [this](ui::Button&) { add_fix(); };
    btn_demo.on_select = [this](ui::Button&) { load_demo(); };
    btn_save.on_select = [this](ui::Button&) { save_csv_kml(); };
    btn_clr.on_select  = [this](ui::Button&) { clear_all(); };

    load_demo();
}

void RfMapView::focus() { nf_x.focus(); }

void RfMapView::add_fix() {
    if (count_ >= MAX_FIXES) {
        txt_stat.set("Max 6 fixes! Tap CLEAR MAP");
        txt_stat.set_style(ui::Theme::getInstance()->fg_red);
        return;
    }
    fixes_[count_++] = {
        static_cast<int16_t>(nf_x.value()),
        static_cast<int16_t>(nf_y.value()),
        static_cast<int16_t>(nf_b.value()),
        static_cast<int16_t>(nf_d.value()),
    };
    solve_target();
    refresh_ui();
    txt_stat.set("Added fix #" + i32_str(static_cast<int32_t>(count_)));
    txt_stat.set_style(ui::Theme::getInstance()->fg_green);
}

void RfMapView::load_demo() {
    count_ = 3;
    fixes_[0] = {-50, -40, 45, -58};
    fixes_[1] = { 50, -30, 320, -54};
    fixes_[2] = {-30,  50, 130, -56};
    solve_target();
    refresh_ui();
    txt_stat.set("Demo 3-fix DF lock loaded");
    txt_stat.set_style(ui::Theme::getInstance()->fg_cyan);
}

void RfMapView::clear_all() {
    count_ = 0;
    solved_ = false;
    est_x_ = 0;
    est_y_ = 0;
    spread_ = 0;
    refresh_ui();
    txt_stat.set("Map cleared - enter fixes");
    txt_stat.set_style(ui::Theme::getInstance()->fg_yellow);
}

void RfMapView::solve_target() {
    solved_ = false;
    if (count_ < 2) return;

    // Closed-form 2D least-squares line intersection using normal vectors:
    // Ray direction d = (sin(brg), cos(brg)), normal n = (cos(brg), -sin(brg)).
    // Line equation: nx * x + ny * y = nx * px + ny * py.
    int64_t a00 = 0, a01 = 0, a11 = 0, b0 = 0, b1 = 0;
    for (size_t i = 0; i < count_; ++i) {
        int64_t nx = cos_deg_q12(fixes_[i].brg);   // Q12
        int64_t ny = -sin_deg_q12(fixes_[i].brg);  // Q12
        int64_t rhs = nx * fixes_[i].x + ny * fixes_[i].y;  // Q12 * units
        a00 += (nx * nx) >> 12;   // Q12
        a01 += (nx * ny) >> 12;   // Q12
        a11 += (ny * ny) >> 12;   // Q12
        b0  += (nx * rhs) >> 12;  // Q12 * units
        b1  += (ny * rhs) >> 12;  // Q12 * units
    }
    int64_t det = (a00 * a11 - a01 * a01);
    if (det < 200000LL && det > -200000LL) return;  // nearly parallel rays

    int64_t x_est = (b0 * a11 - b1 * a01) / det;
    int64_t y_est = (a00 * b1 - a01 * b0) / det;
    if (x_est < -99) x_est = -99;
    if (x_est >  99) x_est =  99;
    if (y_est < -99) y_est = -99;
    if (y_est >  99) y_est =  99;
    est_x_ = static_cast<int16_t>(x_est);
    est_y_ = static_cast<int16_t>(y_est);

    // Mean perpendicular residual in grid units
    int64_t err_sum = 0;
    for (size_t i = 0; i < count_; ++i) {
        int64_t nx = cos_deg_q12(fixes_[i].brg);
        int64_t ny = -sin_deg_q12(fixes_[i].brg);
        int64_t d = (nx * (est_x_ - fixes_[i].x) + ny * (est_y_ - fixes_[i].y)) >> 12;
        if (d < 0) d = -d;
        err_sum += d;
    }
    spread_ = static_cast<int16_t>(err_sum / static_cast<int64_t>(count_));
    solved_ = true;
}

void RfMapView::refresh_ui() {
    map_.set_data(count_, fixes_, solved_, est_x_, est_y_);
    if (solved_) {
        txt_est.set("LOCK X=" + i32_str(est_x_) + " Y=" + i32_str(est_y_) + " +/-" + i32_str(spread_));
        txt_est.set_style((spread_ <= 12) ? ui::Theme::getInstance()->fg_green : ui::Theme::getInstance()->fg_yellow);
    } else {
        txt_est.set("Target: Need >=2 crossing rays");
        txt_est.set_style(ui::Theme::getInstance()->fg_yellow);
    }
    txt_fix.set("Fixes: " + i32_str(static_cast<int32_t>(count_)) + "/6 (N=0 E=90 S=180)");
}

void RfMapView::save_csv_kml() {
    ensure_directory(logs_dir);
    auto csv_path = next_filename_matching_pattern(logs_dir / u"RF_MAP_????.CSV");
    if (csv_path.empty()) {
        txt_stat.set("ERR: SD PATH FAILED");
        txt_stat.set_style(ui::Theme::getInstance()->fg_red);
        return;
    }

    auto f = std::make_unique<File>();
    if (!f || f->create(csv_path).is_valid()) {
        txt_stat.set("ERR: CSV WRITE FAILED");
        txt_stat.set_style(ui::Theme::getInstance()->fg_red);
        return;
    }
    f->write_line("type,id,x,y,bearing_deg,rssi_db,spread");
    for (size_t i = 0; i < count_; ++i) {
        std::string ln = "FIX," + i32_str(static_cast<int32_t>(i + 1)) + "," +
                         i32_str(fixes_[i].x) + "," + i32_str(fixes_[i].y) + "," +
                         i32_str(fixes_[i].brg) + "," + i32_str(fixes_[i].rssi) + ",0";
        f->write_line(ln);
    }
    if (solved_) {
        std::string ln = "EMITTER,0," + i32_str(est_x_) + "," + i32_str(est_y_) + ",0,0," + i32_str(spread_);
        f->write_line(ln);
    }
    f->sync();
    f->close();

    // Write matching .KML alongside .CSV (1 grid unit = 0.0001 deg relative grid)
    auto fmt_deg = [](int32_t units) -> std::string {
        bool neg = units < 0;
        uint32_t u = neg ? static_cast<uint32_t>(-units) : static_cast<uint32_t>(units);
        uint32_t whole = u / 10000u;
        uint32_t frac = u % 10000u;
        std::string fs = i32_str(static_cast<int32_t>(frac));
        while (fs.size() < 4) fs = "0" + fs;
        return (neg ? "-" : "") + i32_str(static_cast<int32_t>(whole)) + "." + fs;
    };

    auto kml_path = csv_path;
    kml_path.replace_extension(u".KML");
    bool kml_ok = false;
    if (!f->create(kml_path).is_valid()) {
        f->write_line("<?xml version=\"1.0\" encoding=\"UTF-8\"?>");
        f->write_line("<kml xmlns=\"http://www.opengis.net/kml/2.2\"><Document>");
        f->write_line("<name>" + csv_path.stem().string() + "</name>");
        for (size_t i = 0; i < count_; ++i) {
            int32_t dx_u = (sin_deg_q12(fixes_[i].brg) * 160) >> 12;
            int32_t dy_u = (cos_deg_q12(fixes_[i].brg) * 160) >> 12;
            std::string p0 = fmt_deg(fixes_[i].x) + "," + fmt_deg(fixes_[i].y) + ",0";
            std::string p1 = fmt_deg(fixes_[i].x + dx_u) + "," + fmt_deg(fixes_[i].y + dy_u) + ",0";
            f->write_line("<Placemark><name>FIX_" + i32_str(static_cast<int32_t>(i + 1)) +
                          "</name><description>brg=" + i32_str(fixes_[i].brg) +
                          " rssi=" + i32_str(fixes_[i].rssi) + "</description><LineString><coordinates>" +
                          p0 + " " + p1 + "</coordinates></LineString></Placemark>");
        }
        if (solved_) {
            f->write_line("<Placemark><name>EMITTER</name><description>spread=" + i32_str(spread_) +
                          "</description><Point><coordinates>" + fmt_deg(est_x_) + "," + fmt_deg(est_y_) +
                          ",0</coordinates></Point></Placemark>");
        }
        f->write_line("</Document></kml>");
        f->sync();
        f->close();
        kml_ok = true;
    }

    txt_stat.set(kml_ok ? ("Saved " + csv_path.stem().string() + " CSV+KML")
                        : ("Saved " + csv_path.filename().string()));
    txt_stat.set_style(ui::Theme::getInstance()->fg_green);
}

}  // namespace ui::external_app::rf_map
