/*
 * GH0STD34D CCTV Vision - Live Wireless Analog CCTV & FPV Video Receiver
 */

#include "ui.hpp"
#include "ui_cam_vision.hpp"
#include "ui_navigation.hpp"
#include "external_app.hpp"

namespace ui::external_app::cam_vision {
void initialize_app(ui::NavigationView& nav) {
    nav.push<CamVisionView>();
}
}  // namespace ui::external_app::cam_vision

extern "C" {

__attribute__((section(".external_app.app_cam_vision.application_information"), used))
application_information_t _application_information_cam_vision = {
    /*.memory_location = */ (uint8_t*)0x00000000,
    /*.externalAppEntry = */ ui::external_app::cam_vision::initialize_app,
    /*.header_version = */ CURRENT_HEADER_VERSION,
    /*.app_version = */ VERSION_MD5,

    /*.app_name = */ "CCTV Vision",
    /*.bitmap_data = */ {
        0x00, 0x00, 0x03, 0xC0, 0x04, 0x20, 0x7F, 0xFE,
        0x80, 0x01, 0x83, 0xC1, 0x8C, 0x31, 0x93, 0xC9,
        0x94, 0x29, 0x94, 0x29, 0x93, 0xC9, 0x8C, 0x31,
        0x83, 0xC1, 0x80, 0x01, 0x7F, 0xFE, 0x00, 0x00
    },
    /*.icon_color = */ ui::Color(92, 212, 255).v,
    /*.menu_location = */ app_location_t::RX,
    /*.desired_menu_position = */ 2,

    /*.m4_app_tag = portapack::spi_flash::image_tag_am_tv */ {'P', 'A', 'M', 'T'},
    /*.m4_app_offset = */ 0x00000000,
};
}
