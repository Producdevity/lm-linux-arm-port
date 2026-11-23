// Luigi's Mansion (USA). The game's code is translated from the player's disc at first
// launch, or compiled in at build time for the reference build (LM_COMPILED).
#include "gcrt/frontend.hpp"
#ifdef LM_SECOND_SCREEN
#include "second_screen/screen.hpp"
#endif

int main(int argc, char** argv) {
    gcrt::GameInfo game{"Luigi's Mansion", 480, {}, "GLME01.symbols.txt", "GLME01.cfg"};
#ifdef LM_COMPILED
    game.program = gcrt::linked_program();
#endif
#ifdef LM_SECOND_SCREEN
    if (argc > 1) lm::second_screen::set_disc(argv[1]);
    game.retrace = lm::second_screen::retrace;
    game.overlay_ready = lm::second_screen::overlay_ready;
#endif
    return gcrt::run_frontend(game, argc, argv);
}
