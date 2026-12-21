/*
 * M1DKN1GHT SAME Alert - All-50-States NOAA Weather Radio SAME / EAS Monitor (RX-ONLY)
 */
#include "ui.hpp"
#include "ui_same_rx.hpp"
#include "ui_navigation.hpp"
#include "external_app.hpp"

namespace ui::external_app::same_rx {
void initialize_app(ui::NavigationView& nav) {
    nav.push<SameRxView>();
}
}  // namespace ui::external_app::same_rx

extern "C" {

__attribute__((section(".external_app.app_same_rx.application_information"), used))
application_information_t _application_information_same_rx = {
    /*.memory_location = */ (uint8_t*)0x00000000,
    /*.externalAppEntry = */ ui::external_app::same_rx::initialize_app,
    /*.header_version = */ CURRENT_HEADER_VERSION,
    /*.app_version = */ VERSION_MD5,

    /*.app_name = */ "SAME Alert",
    /*.bitmap_data = */ {
        0x00, 0x00, 0x01, 0x80, 0x03, 0xC0, 0x06, 0x60,
        0x0C, 0x30, 0x19, 0x98, 0x31, 0x8C, 0x61, 0x86,
        0x61, 0x86, 0xC1, 0x83, 0xC0, 0x03, 0xC1, 0x83,
        0xC1, 0x83, 0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x00
    },
    /*.icon_color = */ ui::Color(255, 132, 0).v,
    /*.menu_location = */ app_location_t::RX,
    /*.desired_menu_position = */ 1,

    /*.m4_app_tag = portapack::spi_flash::image_tag_nfm_audio */ {'P', 'N', 'F', 'M'},
    /*.m4_app_offset = */ 0x00000000,
};
}
