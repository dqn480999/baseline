#pragma once

#include "core/console.hpp"

namespace baseline {

class Application {
public:
    explicit Application(Console& console);
    int run();

private:
    bool disclaimer();
    bool consent();
    void main_loop();

    Console& console_;
};

}
