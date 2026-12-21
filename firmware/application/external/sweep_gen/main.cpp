/*
 * ARMED-GHOST-v9 SweepGen - Visual Signal Generator & Automated RF Sweeper
 */

#include "ui.hpp"
#include "ui_sweep_gen.hpp"
#include "ui_navigation.hpp"
#include "external_app.hpp"

namespace ui::external_app::sweep_gen {
void initialize_app(ui::NavigationView& nav) {
    nav.push<SweepGenView>();
}
}  // namespace ui::external_app::sweep_gen

extern "C" {

__attribute__((section(".external_app.app_sweep_gen.application_information"), used))
application_information_t _application_information_sweep_gen = {
    /*.memory_location = */ (uint8_t*)0x00000000,
    /*.externalAppEntry = */ ui::external_app::sweep_gen::initialize_app,
    /*.header_version = */ CURRENT_HEADER_VERSION,
    /*.app_version = */ VERSION_MD5,

    /*.app_name = */ "SweepGen",
    /*.bitmap_data = */ {
        0x00, 0x00, 0x7F, 0xFE, 0x80, 0x01, 0x80, 0x01,
        0x86, 0x19, 0x89, 0x25, 0x90, 0x43, 0xA0, 0x81,
        0x81, 0x05, 0x82, 0x09, 0x84, 0x11, 0x98, 0x61,
        0x80, 0x01, 0x80, 0x01, 0x7F, 0xFE, 0x00, 0x00
    },
    /*.icon_color = */ ui::Color::green().v,
    /*.menu_location = */ app_location_t::TX,
    /*.desired_menu_position = */ 2,

    /*.m4_app_tag = portapack::spi_flash::image_tag_siggen */ {'P', 'S', 'I', 'G'},
    /*.m4_app_offset = */ 0x00000000,
};
}
