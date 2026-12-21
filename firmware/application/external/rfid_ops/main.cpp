/*
 * HORNET-1 RFID Ops - Oscilloscope Field Analyzer, Wiegand/EM4100/NFC Card Calculator & Lab ISM TX
 */
#include "ui.hpp"
#include "ui_rfid_ops.hpp"
#include "ui_navigation.hpp"
#include "external_app.hpp"

namespace ui::external_app::rfid_ops {
void initialize_app(ui::NavigationView& nav) {
    nav.push<RfidOpsView>();
}
}  // namespace ui::external_app::rfid_ops

extern "C" {

__attribute__((section(".external_app.app_rfid_ops.application_information"), used))
application_information_t _application_information_rfid_ops = {
    /*.memory_location = */ (uint8_t*)0x00000000,
    /*.externalAppEntry = */ ui::external_app::rfid_ops::initialize_app,
    /*.header_version = */ CURRENT_HEADER_VERSION,
    /*.app_version = */ VERSION_MD5,

    /*.app_name = */ "RFID Ops",
    /*.bitmap_data = */ {
        0x00, 0x00, 0x7F, 0xFE, 0x80, 0x01, 0x9E, 0x09,
        0xA1, 0x15, 0xA4, 0x25, 0xA9, 0x25, 0xA9, 0x25,
        0xA4, 0x25, 0xA1, 0x15, 0x9E, 0x09, 0x80, 0x01,
        0x7F, 0xFE, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
    },
    /*.icon_color = */ ui::Color(255, 192, 0).v,
    /*.menu_location = */ app_location_t::TRX,
    /*.desired_menu_position = */ 2,

    /*.m4_app_tag = portapack::spi_flash::image_tag_am_audio */ {'P', 'A', 'M', 'A'},
    /*.m4_app_offset = */ 0x00000000,
};
}
