/*
 * ARMED-GHOST-v7 GeoTune View Header
 */

#ifndef __UI_GEO_PROFILE_HPP__
#define __UI_GEO_PROFILE_HPP__

#include "ui.hpp"
#include "ui_widget.hpp"
#include "ui_navigation.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace ui::external_app::geo_profile {

struct StateRec {
    std::string code{};
    std::string name{};
};

struct CountyRec {
    std::string key{};
    std::string name{};
    uint64_t noaa_hz{162550000ULL};
    uint64_t disp_hz{155475000ULL};
    uint64_t glass_min{150000000ULL};
    uint64_t glass_max{860000000ULL};
};

class GeoProfileView : public ui::View {
   public:
    explicit GeoProfileView(ui::NavigationView& nav);
    void focus() override;
    std::string title() const override { return "GeoTune US RF"; }

   private:
    ui::NavigationView& nav_;

    std::vector<StateRec> states_{};
    std::vector<CountyRec> counties_{};
    std::vector<std::string> towns_{};

    std::string saved_state_{};
    std::string saved_county_{};
    std::string saved_town_{};

    uint64_t state_bmin_{150000000ULL};
    uint64_t state_bmax_{860000000ULL};
    size_t preview_count_{0};

    __attribute__((noinline)) void read_saved_profile();
    __attribute__((noinline)) size_t load_states_only();
    __attribute__((noinline)) size_t load_counties_only(size_t st_idx);
    __attribute__((noinline)) void load_towns_only(size_t st_idx, size_t ct_idx);
    __attribute__((noinline)) void refresh_preview();
    void apply_geo_profile();

    ui::Text text_active{
        {4, 6, 232, 16},
        "ACTIVE: (not set)"};

    ui::Text label_state{
        {6, 32, 56, 16},
        "State:"};
    ui::OptionsField field_state{
        {66, 32},
        21,
        {}};

    ui::Text label_county{
        {6, 56, 56, 16},
        "County:"};
    ui::OptionsField field_county{
        {66, 56},
        21,
        {}};

    ui::Text label_town{
        {6, 80, 56, 16},
        "Town:"};
    ui::OptionsField field_town{
        {66, 80},
        21,
        {}};

    ui::Text text_divider{
        {4, 104, 232, 16},
        "--- AUTO-TUNE PREVIEW ---"};

    ui::Text text_noaa{
        {8, 124, 224, 16},
        "NOAA : --"};

    ui::Text text_disp{
        {8, 142, 224, 16},
        "Disp : --"};

    ui::Text text_span{
        {8, 160, 224, 16},
        "Span : --"};

    ui::Text text_chans{
        {8, 178, 224, 16},
        "List : GEO_ACTIVE"};

    ui::Button button_apply{
        {10, 204, 220, 36},
        "APPLY & TUNE ALL APPS"};

    ui::Text text_status{
        {4, 246, 232, 16},
        "Select State/County/Town"};

    ui::Button button_done{
        {54, 268, 132, 28},
        "DONE / HOME"};
};

}  // namespace ui::external_app::geo_profile

#endif
