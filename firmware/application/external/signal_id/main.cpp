/*
 * M1DKN1GHT Signal ID - Live 14-Band Plain-English RF Environment Detective
 */
#include "ui.hpp"
#include "ui_signal_id.hpp"
#include "ui_navigation.hpp"
#include "external_app.hpp"

namespace ui::external_app::signal_id {
void initialize_app(ui::NavigationView& nav) {
    nav.push<SignalIdView>();
}
}  // namespace ui::external_app::signal_id

extern "C" {

__attribute__((section(".external_app.app_signal_id.application_information"), used))
application_information_t _application_information_signal_id = {
    /*.memory_location = */ (uint8_t*)0x00000000,
    /*.externalAppEntry = */ ui::external_app::signal_id::initialize_app,
    /*.header_version = */ CURRENT_HEADER_VERSION,
    /*.app_version = */ VERSION_MD5,

    /*.app_name = */ "Signal ID",
    /*.bitmap_data = */ {
        0x03, 0xC0, 0x0C, 0x30, 0x10, 0x08, 0x23, 0xC4,
        0x24, 0x24, 0x48, 0x12, 0x49, 0x92, 0x49, 0x92,
        0x48, 0x12, 0x24, 0x24, 0x23, 0xC4, 0x10, 0x08,
        0x0C, 0x30, 0x03, 0xC0, 0x01, 0x80, 0x00, 0x00
    },
    /*.icon_color = */ ui::Color(92, 212, 255).v,
    /*.menu_location = */ app_location_t::RX,
    /*.desired_menu_position = */ 1,

    /*.m4_app_tag = portapack::spi_flash::image_tag_capture */ {'P', 'C', 'A', 'P'},
    /*.m4_app_offset = */ 0x00000000,
};
}
