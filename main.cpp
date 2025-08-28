#include "server.h"
#include <iostream>

int main() {
    unsigned short port;
    int capacity;
    char cmd;

    std::cout << "TCP Chat Server (Phase 1)\n";
    std::cout << "Port: ";
    std::cin >> port;
    std::cout << "Capacity: ";
    std::cin >> capacity;
    std::cout << "Command char (e.g., /): ";
    std::cin >> cmd;

    ChatServer s;
    return s.run(port, capacity, cmd);
}