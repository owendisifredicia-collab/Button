#include "transparent_buttons.h"

// Diagnostic baseline: deliberately performs no game-memory access and installs
// no hooks. This isolates AML module loading from touch-widget integration.
namespace TransparentButtons {
void Init() {
}
} // namespace TransparentButtons
