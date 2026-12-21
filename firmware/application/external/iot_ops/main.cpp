/*
 * M1DKN1GHT IoT Ops - Live Sub-GHz Protocol Decoder, BLE Smart/Tag Scanner & Authorized OOK Replay
 */
#include "ui.hpp"
#include "ui_iot_ops.hpp"
#include "ui_navigation.hpp"
#include "external_app.hpp"

namespace ui::external_app::iot_ops {
void initialize_app(ui::NavigationView& nav) {
    nav.push<IotOpsView>();
}
}  // namespace ui::external_app::iot_ops

extern "C" {

__attribute__((section(".external_app.app_iot_ops.application_information"), used))
application_information_t _application_information_iot_ops = {
    /*.memory_location = */ (uint8_t*)0x00000000,
    /*.externalAppEntry = */ ui::external_app::iot_ops::initialize_app,
    /*.header_version = */ CURRENT_HEADER_VERSION,
    /*.app_version = */ VERSION_MD5,

    /*.app_name = */ "IoT Ops",
    /*.bitmap_data = */ {
        0x00, 0x00, 0x03, 0xC0, 0x0C, 0x30, 0x10, 0x08,
        0x23, 0xC4, 0x24, 0x24, 0x48, 0x12, 0x49, 0x92,
        0x49, 0x92, 0x48, 0x12, 0x24, 0x24, 0x23, 0xC4,
        0x10, 0x08, 0x0C, 0x30, 0x03, 0xC0, 0x00, 0x00
    },
    /*.icon_color = */ ui::Color(92, 212, 255).v,
    /*.menu_location = */ app_location_t::TRX,
    /*.desired_menu_position = */ 1,

    // PSGD (29 KB) >= PBTR (20 KB) >= POOK (9.7 KB) — zero M4 code overlap when switching live
    /*.m4_app_tag = portapack::spi_flash::image_tag_subghzd */ {'P', 'S', 'G', 'D'},
    /*.m4_app_offset = */ 0x00000000,
};
}
