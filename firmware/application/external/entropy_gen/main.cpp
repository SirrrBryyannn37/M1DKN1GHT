/*
 * ARMED-GHOST-v9 EntropyGen - Air-Gapped RF-Noise TRNG OPSEC Key & MAC Generator
 */
#include "ui.hpp"
#include "ui_entropy_gen.hpp"
#include "ui_navigation.hpp"
#include "external_app.hpp"

namespace ui::external_app::entropy_gen {
void initialize_app(ui::NavigationView& nav) {
    nav.push<EntropyGenView>();
}
}  // namespace ui::external_app::entropy_gen

extern "C" {

__attribute__((section(".external_app.app_entropy_gen.application_information"), used))
application_information_t _application_information_entropy_gen = {
    /*.memory_location = */ (uint8_t*)0x00000000,
    /*.externalAppEntry = */ ui::external_app::entropy_gen::initialize_app,
    /*.header_version = */ CURRENT_HEADER_VERSION,
    /*.app_version = */ VERSION_MD5,

    /*.app_name = */ "EntropyGen",
    /*.bitmap_data = */ {
        0x00, 0x00, 0x3C, 0x3C, 0x66, 0x66, 0x42, 0x42,
        0x5A, 0x5A, 0x42, 0x42, 0x3C, 0x3C, 0x00, 0x00,
        0x07, 0xE0, 0x18, 0x18, 0x23, 0xC4, 0x24, 0x24,
        0x24, 0x24, 0x18, 0x18, 0x07, 0xE0, 0x00, 0x00
    },
    /*.icon_color = */ ui::Color(186, 62, 255).v,
    /*.menu_location = */ app_location_t::UTILITIES,
    /*.desired_menu_position = */ 4,

    /*.m4_app_tag = portapack::spi_flash::image_tag_capture */ {'P', 'C', 'A', 'P'},
    /*.m4_app_offset = */ 0x00000000,
};
}
