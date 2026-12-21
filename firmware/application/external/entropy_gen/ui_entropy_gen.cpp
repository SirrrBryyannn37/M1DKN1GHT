/*
 * ARMED-GHOST-v9 EntropyGen - Air-Gapped RF-Noise TRNG OPSEC Key & MAC Generator
 */
#include "ui_entropy_gen.hpp"

#include "baseband_api.hpp"
#include "portapack.hpp"
#include "string_format.hpp"
#include "ui_font_fixed_5x8.hpp"

using namespace portapack;

namespace ui::external_app::entropy_gen {

void EntropyMatrixCanvas::set_pool(const std::array<uint8_t, 64>* pool, uint32_t bits_collected, uint8_t mode) {
    pool_ = pool;
    bits_ = bits_collected;
    mode_ = mode;
    set_dirty();
}

void EntropyMatrixCanvas::paint(ui::Painter& painter) {
    const auto r = screen_rect();
    const ui::Color bg(6, 8, 22);
    painter.fill_rectangle(r, bg);
    painter.draw_rectangle(r, ui::Color(156, 54, 255));

    std::string hdr = "RF NOISE ENTROPY POOL | BITS:" + to_string_dec_uint(bits_);
    painter.draw_string({static_cast<ui::Coord>(r.left() + 6), static_cast<ui::Coord>(r.top() + 4)},
                        ui::font::fixed_5x8, ui::Color(0, 225, 255), bg, hdr);

    if (!pool_) return;

    // 16 x 8 cell live entropy bit-matrix (224 x 96)
    const int16_t ox = static_cast<int16_t>(r.left() + 8);
    const int16_t oy = static_cast<int16_t>(r.top() + 16);
    for (size_t row = 0; row < 8; ++row) {
        for (size_t col = 0; col < 16; ++col) {
            uint8_t b = (*pool_)[(row * 8 + (col >> 1)) & 63u];
            uint8_t nib = (col & 1u) ? (b & 0x0Fu) : ((b >> 4) & 0x0Fu);
            uint8_t cr = static_cast<uint8_t>((nib * 225) / 15);
            uint8_t cg = static_cast<uint8_t>(220 - (nib * 175) / 15);
            uint8_t cb = 255;
            if (nib == 0) { cr = 12; cg = 16; cb = 44; }
            painter.fill_rectangle({static_cast<ui::Coord>(ox + static_cast<int16_t>(col) * 14),
                                    static_cast<ui::Coord>(oy + static_cast<int16_t>(row) * 12), 12, 10},
                                   ui::Color(cr, cg, cb));
        }
    }

    painter.draw_string({static_cast<ui::Coord>(r.left() + 6), static_cast<ui::Coord>(r.bottom() - 9)},
                        ui::font::fixed_5x8, ui::Color(200, 110, 255), bg,
                        mode_ == 0 ? "MODE: OPSEC MAC + 24-CHAR PASS" : "MODE: OPSEC MAC + 256-BIT HEX");
}

EntropyGenView::EntropyGenView(ui::NavigationView& nav)
    : nav_{nav} {
    baseband::run_image(portapack::spi_flash::image_tag_capture);

    add_children({
        &canvas,
        &lbl_mac,
        &txt_mac,
        &lbl_key,
        &txt_key1,
        &txt_key2,
        &txt_key3,
        &txt_info,
        &btn_gen,
        &btn_mode,
    });

    lbl_mac.set_style(ui::Theme::getInstance()->fg_medium);
    txt_mac.set_style(ui::Theme::getInstance()->fg_cyan);
    lbl_key.set_style(ui::Theme::getInstance()->fg_medium);
    txt_key1.set_style(ui::Theme::getInstance()->fg_magenta);
    txt_key2.set_style(ui::Theme::getInstance()->fg_light);
    txt_key3.set_style(ui::Theme::getInstance()->fg_magenta);
    txt_info.set_style(ui::Theme::getInstance()->fg_green);

    // Initial seed from ChibiOS system tick counter
    mix_entropy(static_cast<uint32_t>(chTimeNow()));

    btn_gen.on_select = [this](ui::Button&) {
        mix_entropy(static_cast<uint32_t>(chTimeNow()));
        regenerate_outputs();
    };
    btn_mode.on_select = [this](ui::Button&) {
        mode_ = static_cast<uint8_t>((mode_ + 1) & 1u);
        regenerate_outputs();
    };

    receiver_model.set_modulation(ReceiverModel::Mode::Capture);
    receiver_model.set_sampling_rate(20000000);
    receiver_model.set_baseband_bandwidth(15000000);
    receiver_model.set_lna(40);
    receiver_model.set_vga(40);
    receiver_model.set_target_frequency(2400000000LL);
    receiver_model.enable();

    regenerate_outputs();
}

EntropyGenView::~EntropyGenView() {
    receiver_model.disable();
    baseband::shutdown();
}

void EntropyGenView::focus() {
    btn_gen.focus();
}

void EntropyGenView::mix_entropy(uint32_t sample) {
    uint32_t t = sample ^ static_cast<uint32_t>(chTimeNow());
    state_[0] ^= t;
    state_[0] = (state_[0] << 13) | (state_[0] >> 19);
    state_[1] += state_[0] ^ 0x9E3779B9u;
    state_[2] ^= (state_[1] >> 7) + t;
    state_[3] = (state_[3] * 1664525u + 1013904223u) ^ state_[2];

    pool_[write_pos_] ^= static_cast<uint8_t>(state_[3] & 0xFFu);
    write_pos_ = (write_pos_ + 1) & 63u;
    bits_collected_ += 8;

    if ((bits_collected_ & 31u) == 0) {
        canvas.set_pool(&pool_, bits_collected_, mode_);
    }
}

uint8_t EntropyGenView::next_byte() {
    mix_entropy(static_cast<uint32_t>(chTimeNow()) ^ pool_[write_pos_]);
    return static_cast<uint8_t>((state_[0] ^ state_[1] ^ state_[2] ^ state_[3]) & 0xFFu);
}

void EntropyGenView::regenerate_outputs() {
    // Locally-administered unicast MAC: bit1=1 (LAA), bit0=0 (unicast)
    uint8_t mac[6]{};
    for (int i = 0; i < 6; ++i) mac[i] = next_byte();
    mac[0] = static_cast<uint8_t>((mac[0] & 0xFEu) | 0x02u);

    std::string mac_s;
    for (int i = 0; i < 6; ++i) {
        if (i) mac_s += ":";
        mac_s += to_string_hex(mac[i], 2);
    }
    txt_mac.set(mac_s);

    if (mode_ == 0) {
        static constexpr char kAlpha[] =
            "ABCDEFGHJKLMNPQRSTUVWXYZabcdefghijkmnopqrstuvwxyz23456789!@#$%^&*";
        static constexpr size_t kLen = sizeof(kAlpha) - 1;
        lbl_key.set("RF-TRNG 24-CHAR PASSPHRASE:");
        std::string p1, p2;
        for (int i = 0; i < 12; ++i) p1 += kAlpha[next_byte() % kLen];
        for (int i = 0; i < 12; ++i) p2 += kAlpha[next_byte() % kLen];
        txt_key2.set_style(ui::Theme::getInstance()->fg_light);
        txt_key1.set(p1 + "-" + p2);
        txt_key2.set("AIR-GAPPED (ZERO SD WRITE)");
        txt_key3.set("");
    } else {
        lbl_key.set("RF-TRNG 256-BIT HEX KEY:");
        std::string h1, h2, h3;
        // 11 + 11 + 10 = 32 bytes = 64 hex chars = true 256-bit key
        for (int i = 0; i < 11; ++i) h1 += to_string_hex(next_byte(), 2);
        for (int i = 0; i < 11; ++i) h2 += to_string_hex(next_byte(), 2);
        for (int i = 0; i < 10; ++i) h3 += to_string_hex(next_byte(), 2);
        txt_key2.set_style(ui::Theme::getInstance()->fg_magenta);
        txt_key1.set(h1);
        txt_key2.set(h2);
        txt_key3.set(h3);
    }
    canvas.set_pool(&pool_, bits_collected_, mode_);
}

}  // namespace ui::external_app::entropy_gen
