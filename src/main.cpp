#include "gcrt/frontend.hpp"
#ifdef LM_OVERLAY
#include "game_options.hpp"
#include "second_screen/screen.hpp"
#endif

int main(int argc, char** argv) {
    gcrt::GameInfo game{"Luigi's Mansion", 480, {}, "GLME01.symbols.txt", "GLME01.cfg"};
#ifdef LM_COMPILED
    game.program = gcrt::linked_program();
#endif
#ifdef LM_OVERLAY
    if (argc > 1) lm::second_screen::set_disc(argv[1]);
    game.retrace = lm::second_screen::retrace;
    game.overlay_ready = [] {
        lm::options::register_page();
        lm::second_screen::overlay_ready();
    };
    game.pad = lm::options::adjust;
#endif
    return gcrt::run_frontend(game, argc, argv);
}
