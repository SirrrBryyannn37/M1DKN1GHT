/*
 * ARMED-GHOST-v7 RF Calc External App (FSPL Foxhunt Distance, dBm<->mW & US Band Reference)
 */
#include "ui.hpp"
#include "ui_rf_calc.hpp"
#include "ui_navigation.hpp"
#include "external_app.hpp"

namespace ui::external_app::rf_calc {
void initialize_app(ui::NavigationView& nav) {
    nav.push<RfCalcView>();
}
}  // namespace ui::external_app::rf_calc

extern "C" {
__attribute__((section(".external_app.app_rf_calc.application_information"), used))
application_information_t _application_information_rf_calc = {
    /*.memory_location = */ (uint8_t*)0x00000000,
    /*.externalAppEntry = */ ui::external_app::rf_calc::initialize_app,
    /*.header_version = */ CURRENT_HEADER_VERSION,
    /*.app_version = */ VERSION_MD5,

    /*.app_name = */ "RF Calc",
    /*.bitmap_data = */ {
        0x3F, 0xFC, 0x20, 0x04, 0x2F, 0xF4, 0x28, 0x14,
        0x2F, 0xF4, 0x20, 0x04, 0x2C, 0x34, 0x2C, 0x34,
        0x20, 0x04, 0x2C, 0x34, 0x2C, 0x34, 0x20, 0x04,
        0x2C, 0x34, 0x2C, 0x34, 0x20, 0x04, 0x3F, 0xFC
    },
    /*.icon_color = */ ui::Color::yellow().v,
    /*.menu_location = */ app_location_t::UTILITIES,
    /*.desired_menu_position = */ 5,

    /*.m4_app_tag = portapack::spi_flash::image_tag_none */ {0, 0, 0, 0},
    /*.m4_app_offset = */ 0x00000000,
};
}
