/*
 * ARMED-GHOST-v8 SatImage - Live Weather Satellite False-Color Earth Imager
 */

#include "ui.hpp"
#include "ui_sat_image.hpp"
#include "ui_navigation.hpp"
#include "external_app.hpp"

namespace ui::external_app::sat_image {
void initialize_app(ui::NavigationView& nav) {
    nav.push<SatImageView>();
}
}  // namespace ui::external_app::sat_image

extern "C" {

__attribute__((section(".external_app.app_sat_image.application_information"), used))
application_information_t _application_information_sat_image = {
    /*.memory_location = */ (uint8_t*)0x00000000,
    /*.externalAppEntry = */ ui::external_app::sat_image::initialize_app,
    /*.header_version = */ CURRENT_HEADER_VERSION,
    /*.app_version = */ VERSION_MD5,

    /*.app_name = */ "SatImage",
    /*.bitmap_data = */ {
        0x1C, 0x00, 0x3E, 0x00, 0x7F, 0x00, 0x3E, 0x10,
        0x1C, 0x38, 0x08, 0x7C, 0x04, 0xFE, 0x03, 0xEF,
        0x07, 0xC7, 0x0F, 0x82, 0x1F, 0x00, 0x0E, 0x1C,
        0x04, 0x3E, 0x00, 0x7F, 0x00, 0x3E, 0x00, 0x1C
    },
    /*.icon_color = */ ui::Color::blue().v,
    /*.menu_location = */ app_location_t::RX,
    /*.desired_menu_position = */ 1,

    /*.m4_app_tag = portapack::spi_flash::image_tag_noaaapt_rx */ {'P', 'N', 'O', 'A'},
    /*.m4_app_offset = */ 0x00000000,
};
}
