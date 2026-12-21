/*
 * ARMED-GHOST-v9 RfSentry - Unattended RF Tripwire & Burst Timeline Logger
 */
#include "ui.hpp"
#include "ui_rf_sentry.hpp"
#include "ui_navigation.hpp"
#include "external_app.hpp"

namespace ui::external_app::rf_sentry {
void initialize_app(ui::NavigationView& nav) {
    nav.push<RfSentryView>();
}
}  // namespace ui::external_app::rf_sentry

extern "C" {

__attribute__((section(".external_app.app_rf_sentry.application_information"), used))
application_information_t _application_information_rf_sentry = {
    /*.memory_location = */ (uint8_t*)0x00000000,
    /*.externalAppEntry = */ ui::external_app::rf_sentry::initialize_app,
    /*.header_version = */ CURRENT_HEADER_VERSION,
    /*.app_version = */ VERSION_MD5,

    /*.app_name = */ "RfSentry",
    /*.bitmap_data = */ {
        0x01, 0x80, 0x03, 0xC0, 0x07, 0xE0, 0x0D, 0xB0,
        0x19, 0x98, 0x31, 0x8C, 0x61, 0x86, 0xFF, 0xFF,
        0xFF, 0xFF, 0x61, 0x86, 0x31, 0x8C, 0x19, 0x98,
        0x0D, 0xB0, 0x07, 0xE0, 0x03, 0xC0, 0x01, 0x80
    },
    /*.icon_color = */ ui::Color(60, 145, 255).v,
    /*.menu_location = */ app_location_t::RX,
    /*.desired_menu_position = */ 7,

    /*.m4_app_tag = portapack::spi_flash::image_tag_capture */ {'P', 'C', 'A', 'P'},
    /*.m4_app_offset = */ 0x00000000,
};
}
