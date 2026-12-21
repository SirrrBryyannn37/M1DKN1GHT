/*
 * M1DKN1GHT Threat Sweep - 1-Tap Automated Hotel / Airbnb / Car Counter-Surveillance Sweep
 */
#include "ui.hpp"
#include "ui_threat_sweep.hpp"
#include "ui_navigation.hpp"
#include "external_app.hpp"

namespace ui::external_app::threat_sweep {
void initialize_app(ui::NavigationView& nav) {
    nav.push<ThreatSweepView>();
}
}  // namespace ui::external_app::threat_sweep

extern "C" {

__attribute__((section(".external_app.app_threat_sweep.application_information"), used))
application_information_t _application_information_threat_sweep = {
    /*.memory_location = */ (uint8_t*)0x00000000,
    /*.externalAppEntry = */ ui::external_app::threat_sweep::initialize_app,
    /*.header_version = */ CURRENT_HEADER_VERSION,
    /*.app_version = */ VERSION_MD5,

    /*.app_name = */ "ThreatSweep",
    /*.bitmap_data = */ {
        0x03, 0xC0, 0x1F, 0xF8, 0x38, 0x1C, 0x60, 0x06,
        0x63, 0xC6, 0x64, 0x26, 0x69, 0x96, 0x69, 0x96,
        0x34, 0x2C, 0x1B, 0xD8, 0x0C, 0x30, 0x06, 0x60,
        0x03, 0xC0, 0x01, 0x80, 0x00, 0x00, 0x00, 0x00
    },
    /*.icon_color = */ ui::Color(255, 68, 54).v,
    /*.menu_location = */ app_location_t::RX,
    /*.desired_menu_position = */ 1,

    // PBTR (20.1 KB) covers PBTR + PCAP (19.9 KB) cleanly in 40 KiB m4_code
    /*.m4_app_tag = portapack::spi_flash::image_tag_btle_rx */ {'P', 'B', 'T', 'R'},
    /*.m4_app_offset = */ 0x00000000,
};
}
