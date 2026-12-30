// The settings: RecompFrontend's General, Controls, Graphics, Sound and Mods tabs, with its default bindings. Its own
// Graphics options carry what a recomp needs: Resolution and MS Anti-Aliasing (high resolution), Framerate
// (interpolation to the display's rate) and Aspect Ratio and HUD Placement (widescreen). The General tab ends with the
// board's options, Board Movement and Map Scrolling, which lib/mario-party-engine's src/board_options.cpp words and
// us.toml hooks, then Character Models (src/character_models.cpp in the engine; src/game/character_models.cpp swaps the
// models) and Message Box Text (src/window_text.cpp in the engine; patches/window_text.c hides the text). The Graphics
// tab ends with Input Lag (src/input_lag.cpp in the engine) and Background Colors (src/background_colors.cpp in the
// engine).

#include <atomic>
#include <filesystem>
#include <string>
#include <variant>
#include <vector>

#include "recomp.h"

#include "recompui/config.h"
#include "recompui/renderer.h"
#include "util/file.h"
#include "../../lib/mario-party-engine/src/board_options.h"
#include "../../lib/mario-party-engine/src/character_models.h"
#include "../../lib/mario-party-engine/src/input_lag.h"
#include "../../lib/mario-party-engine/src/background_colors.h"
#include "../../lib/mario-party-engine/src/default_controls.h"
#include "../../lib/mario-party-engine/src/fast_forward.h"
#include "../../lib/mario-party-engine/src/rewind.h"
#include "../../lib/mario-party-engine/src/match_settings.h"
#include "../../lib/mario-party-engine/src/texture_filter.h"
#include "../../lib/mario-party-engine/src/window_text.h"
#include "marioparty.h"


namespace {
    enum class Zoom2DBackgrounds {
        ZoomToFill,
        Original4x3,
        OptionCount
    };
    const std::vector<recomp::config::ConfigOptionEnumOption> zoom_2d_bg_options = {
        {Zoom2DBackgrounds::ZoomToFill, "Zoom to Fill", "Zoom to Fill"},
        {Zoom2DBackgrounds::Original4x3, "4:3", "4:3"},
    };
    const std::string zoom_2d_bg_option = "zoom_2d_backgrounds";
    constexpr Zoom2DBackgrounds default_zoom_2d_bg = Zoom2DBackgrounds::ZoomToFill;

    std::atomic<Zoom2DBackgrounds> zoom_2d_backgrounds{default_zoom_2d_bg};

    void set_zoom_2d_bg(Zoom2DBackgrounds mode) {
        zoom_2d_backgrounds.store(mode, std::memory_order_relaxed);
    }
}

extern "C" void recomp_zoom_2d_backgrounds(uint8_t* rdram, recomp_context* ctx) {
    (void)rdram;
    // The host's in an online match: the zoom writes game memory (src/game/netplay.cpp).
    uint32_t mode = mp_match_setting(zoom_2d_bg_option, uint32_t(zoom_2d_backgrounds.load(std::memory_order_relaxed)));
    ctx->r2 = mode == uint32_t(Zoom2DBackgrounds::ZoomToFill) ? 1 : 0;
}

// recomp_texture_filter_original(): whether Texture Filtering is Original rather than Nearest (patches/sea_filter.c).
extern "C" void recomp_texture_filter_original(uint8_t* rdram, recomp_context* ctx) {
    (void)rdram;
    auto value = recompui::config::get_graphics_config().get_option_value(recompui::config::graphics::options::tf_option);
    ctx->r2 = (static_cast<recompui::renderer::TextureFilter>(std::get<uint32_t>(value)) ==
               recompui::renderer::TextureFilter::Original) ? 1 : 0;
}

// recomp_background_colors_full(): whether Background Colors is Full Color (patches/sky_gradient.c).
extern "C" void recomp_background_colors_full(uint8_t* rdram, recomp_context* ctx) {
    (void)rdram;
    ctx->r2 = mp_background_colors_on() ? 1 : 0;
}

void marioparty::init_config() {
    std::filesystem::path app_dir = recompui::file::get_app_folder_path();
    if (!app_dir.empty()) {
        std::filesystem::create_directories(app_dir);
    }

    recompui::config::GeneralTabOptions general_options{};
    general_options.has_rumble_strength = true;
    general_options.has_gyro_sensitivity = true;
    general_options.has_mouse_sensitivity = true;
    recomp::config::Config& general = recompui::config::create_general_tab(general_options);
    mp_board_options::add(general);
    mp_character_models::add(general);
    mp_window_text::add(general);
    mp_fast_forward::add(general);
    mp_rewind::add(general);
    mp_default_controls::set();
    recompui::config::create_controls_tab();
    recomp::config::Config& graphics = recompui::config::create_graphics_tab();
    mp_texture_filter::default_nearest(graphics);
    mp_input_lag::add(graphics);
    mp_background_colors::add(graphics);
    graphics.add_enum_option(
        zoom_2d_bg_option,
        "2D Backgrounds",
        "How 4:3 2D background artwork is displayed in widescreen."
        "<br/>"
        "<b>Zoom to Fill:</b> zooms 2D backgrounds to fill widescreen displays. "
        "<b>4:3:</b> keeps 2D backgrounds in their original uncropped 4:3 framing.",
        zoom_2d_bg_options,
        default_zoom_2d_bg
    );
    set_zoom_2d_bg(default_zoom_2d_bg);
    graphics.add_option_change_callback(zoom_2d_bg_option,
        [](recomp::config::ConfigValueVariant cur_value, recomp::config::ConfigValueVariant,
            recomp::config::OptionChangeContext change_context) {
            if (change_context != recomp::config::OptionChangeContext::Temporary) {
                set_zoom_2d_bg(static_cast<Zoom2DBackgrounds>(std::get<uint32_t>(cur_value)));
            }
        });
    recompui::config::create_sound_tab();
    recompui::config::create_mods_tab();
    recompui::config::finalize();
}
