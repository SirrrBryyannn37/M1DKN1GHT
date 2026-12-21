/*
 * ARMED-GHOST-v7 FoxMap External App (2D Tactical Bearing Triangulation & Emitter Mapper)
 */
#include "ui.hpp"
#include "ui_rf_map.hpp"
#include "ui_navigation.hpp"
#include "external_app.hpp"

namespace ui::external_app::rf_map {
void initialize_app(ui::NavigationView& nav) {
    nav.push<RfMapView>();
}
}  // namespace ui::external_app::rf_map

extern "C" {
__attribute__((section(".external_app.app_rf_map.application_information"), used))
application_information_t _application_information_rf_map = {
    /*.memory_location = */ (uint8_t*)0x00000000,
    /*.externalAppEntry = */ ui::external_app::rf_map::initialize_app,
    /*.header_version = */ CURRENT_HEADER_VERSION,
    /*.app_version = */ VERSION_MD5,

    /*.app_name = */ "FoxMap",
    /*.bitmap_data = */ {
        0x03, 0xC0, 0x0C, 0x30, 0x10, 0x08, 0x21, 0x84,
        0x23, 0xC4, 0x23, 0xC4, 0x21, 0x84, 0x10, 0x08,
        0x08, 0x10, 0x04, 0x20, 0x02, 0x40, 0x01, 0x80,
        0x00, 0x00, 0xFF, 0xFF, 0x81, 0x81, 0xFF, 0xFF
    },
    /*.icon_color = */ ui::Color::green().v,
    /*.menu_location = */ app_location_t::UTILITIES,
    /*.desired_menu_position = */ 6,

    /*.m4_app_tag = portapack::spi_flash::image_tag_none */ {0, 0, 0, 0},
    /*.m4_app_offset = */ 0x00000000,
};
}
