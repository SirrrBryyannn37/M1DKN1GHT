/*
 * ARMED-GHOST-v9 TireWatch - Live 2D Vehicle & TPMS Sensor Arrival Radar
 */

#include "ui.hpp"
#include "ui_tire_watch.hpp"
#include "ui_navigation.hpp"
#include "external_app.hpp"

namespace ui::external_app::tire_watch {
void initialize_app(ui::NavigationView& nav) {
    nav.push<TireWatchView>();
}
}  // namespace ui::external_app::tire_watch

extern "C" {

__attribute__((section(".external_app.app_tire_watch.application_information"), used))
application_information_t _application_information_tire_watch = {
    /*.memory_location = */ (uint8_t*)0x00000000,
    /*.externalAppEntry = */ ui::external_app::tire_watch::initialize_app,
    /*.header_version = */ CURRENT_HEADER_VERSION,
    /*.app_version = */ VERSION_MD5,

    /*.app_name = */ "TireWatch",
    /*.bitmap_data = */ {
        0x03, 0xC0, 0x0F, 0xF0, 0x1F, 0xF8, 0x38, 0x1C,
        0x70, 0x0E, 0x7F, 0xFE, 0x7F, 0xFE, 0x79, 0x9E,
        0x79, 0x9E, 0x7F, 0xFE, 0x7F, 0xFE, 0x70, 0x0E,
        0x38, 0x1C, 0x1F, 0xF8, 0x0F, 0xF0, 0x03, 0xC0
    },
    /*.icon_color = */ ui::Color(28, 136, 255).v,
    /*.menu_location = */ app_location_t::RX,
    /*.desired_menu_position = */ 5,

    /*.m4_app_tag = portapack::spi_flash::image_tag_tpms */ {'P', 'T', 'P', 'M'},
    /*.m4_app_offset = */ 0x00000000,
};
}
