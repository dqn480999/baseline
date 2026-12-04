#include "app/application.hpp"
#include "core/console.hpp"

int main() {
    baseline::Console console;
    baseline::Application application(console);
    return application.run();
}
