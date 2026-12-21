/*
 * M1DKN1GHT Emergency Hub - All-50-States Emergency RF Receiver, NOAA Auto-Lock & Visual SOS Beacon
 * Strictly RX-ONLY (zero RF transmit capability).
 */

#include "ui.hpp"
#include "ui_emg_hub.hpp"
#include "ui_navigation.hpp"
#include "external_app.hpp"

namespace ui::external_app::emg_hub {
void initialize_app(ui::NavigationView& nav) {
    nav.push<EmgHubView>();
}
}  // namespace ui::external_app::emg_hub

extern "C" {

__attribute__((section(".external_app.app_emg_hub.application_information"), used))
application_information_t _application_information_emg_hub = {
    /*.memory_location = */ (uint8_t*)0x00000000,
    /*.externalAppEntry = */ ui::external_app::emg_hub::initialize_app,
    /*.header_version = */ CURRENT_HEADER_VERSION,
    /*.app_version = */ VERSION_MD5,

    /*.app_name = */ "Emergency",
    /*.bitmap_data = */ {
        0x00, 0x00, 0xE0, 0x07, 0xE0, 0x07, 0xE0, 0x07,
        0xE0, 0x07, 0xFE, 0x7F, 0xFE, 0x7F, 0xFE, 0x7F,
        0xFE, 0x7F, 0xFE, 0x7F, 0xFE, 0x7F, 0xE0, 0x07,
        0xE0, 0x07, 0xE0, 0x07, 0xE0, 0x07, 0x00, 0x00
    },
    /*.icon_color = */ ui::Color(92, 212, 255).v,
    /*.menu_location = */ app_location_t::RX,
    /*.desired_menu_position = */ 0,

    /*.m4_app_tag = portapack::spi_flash::image_tag_am_audio */ {'P', 'A', 'M', 'A'},  // Largest of PAMA(23360)/PNFM(22432)
    /*.m4_app_offset = */ 0x00000000,
};
}
