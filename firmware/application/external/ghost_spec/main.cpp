/*
 * ARMED-GHOST-v8 GhostSpec - Live 2D Color Waterfall & Multi-Mode Audio Receiver
 */

#include "ui.hpp"
#include "ui_ghost_spec.hpp"
#include "ui_navigation.hpp"
#include "external_app.hpp"

namespace ui::external_app::ghost_spec {
void initialize_app(ui::NavigationView& nav) {
    nav.push<GhostSpecView>();
}
}  // namespace ui::external_app::ghost_spec

extern "C" {

__attribute__((section(".external_app.app_ghost_spec.application_information"), used))
application_information_t _application_information_ghost_spec = {
    /*.memory_location = */ (uint8_t*)0x00000000,
    /*.externalAppEntry = */ ui::external_app::ghost_spec::initialize_app,
    /*.header_version = */ CURRENT_HEADER_VERSION,
    /*.app_version = */ VERSION_MD5,

    /*.app_name = */ "HornetSpec",
    /*.bitmap_data = */ {
        0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0x01, 0xC0,
        0x01, 0xC0, 0x11, 0xC4, 0x39, 0xCE, 0x39, 0xCE,
        0x7D, 0xDF, 0xFF, 0xFF, 0xAA, 0xAA, 0x55, 0x55,
        0xAA, 0xAA, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00
    },
    /*.icon_color = */ ui::Color(255, 176, 0).v,
    /*.menu_location = */ app_location_t::RX,
    /*.desired_menu_position = */ 4,

    /*.m4_app_tag = portapack::spi_flash::image_tag_am_audio */ {'P', 'A', 'M', 'A'},  // Largest of PAMA/PNFM/PWFM/PSPE so run_image never overwrites app code
    /*.m4_app_offset = */ 0x00000000,
};
}
