#pragma once
#include "platform.h"
#include <string>
#include <vector>
#include <unordered_map>

struct Client {
    SOCKET s = INVALID_SOCKET;
    bool   registered = false;
    std::string username;
};

class ChatServer {
public:
    // Blocks: runs select() loop; returns nonzero on fatal error.
    int run(unsigned short port, int capacity, char cmdChar);

private:
    SOCKET listen_ = INVALID_SOCKET;
    std::vector<Client> clients_;
    std::unordered_map<std::string, std::string> users_; // username->password (Phase 1: in-memory)
    char cmd_ = '/';

    int  sendFramed(SOCKET s, const char* data, int len);
    int  recvFramed(SOCKET s, std::string& out);
    void closeSocket(SOCKET& s);
};