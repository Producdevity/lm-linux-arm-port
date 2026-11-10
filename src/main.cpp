// Luigi's Mansion (USA). The game's code is translated from the player's disc at first
// launch, or compiled in at build time for the reference build (LM_COMPILED).
#include "gcrt/frontend.hpp"

int main(int argc, char** argv) {
    gcrt::GameInfo game{"Luigi's Mansion", 480, {}, "GLME01.symbols.txt", "GLME01.cfg"};
#ifdef LM_COMPILED
    game.program = gcrt::linked_program();
#endif
    return gcrt::run_frontend(game, argc, argv);
}
