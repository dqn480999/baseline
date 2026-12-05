#pragma once

#include "core/console.hpp"

namespace baseline::modules {

void debloat(Console& console);
void performance(Console& console);
void software(Console& console);
void network(Console& console);
void diagnostics(Console& console);
void restore(Console& console);
void quick_setup(Console& console);
void tools(Console& console);
void guard(Console& console);
void health_check(Console& console);
void interface(Console& console);
void monitor(Console& console);
void internet(Console& console);
void files(Console& console);
void telegram_proxy(Console& console);
void deep_cleanup(Console& console);
int guard_silent();

}
