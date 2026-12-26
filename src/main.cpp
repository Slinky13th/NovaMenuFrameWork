#include <iostream>
#include "nova/core/command_registry.hpp"

int main() {
    std::cout << "Welcome to GTA5 Mod Menu!" << std::endl;

    nova::CommandRegistry registry;

    bool ok = registry.registerCommand("hello", []() {
        std::cout << "Hello from the 'hello' command!" << std::endl;
    });
    if (!ok) {
        std::cerr << "Failed to register command 'hello'." << std::endl;
        return 1;
    }

    if (registry.execute("hello")) {
        std::cout << "Command 'hello' executed successfully." << std::endl;
    } else {
        std::cerr << "Failed to execute command 'hello'." << std::endl;
        return 1;
    }

    return 0;
}
