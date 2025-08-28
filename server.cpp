#include "server.h"
#include <iostream>
#include <algorithm>

int ChatServer::sendFramed(SOCKET s, const char* data, int len) {
    if (len < 0 || len > 255) return -10;
    unsigned char L = (unsigned char)len;
    int r = send_all(s, (const char*)&L, 1);
    if (r <= 0) return r;
    if (L == 0) return 1;
    return send_all(s, data, L);
}

int ChatServer::recvFramed(SOCKET s, std::string& out) {
    unsigned char L = 0;
    int r = recv_all(s, (char*)&L, 1);
    if (r <= 0) return r;

    out.resize(L);
    if (L == 0) return 1;            // nothing to read

    // C++11-safe writable pointer
    return recv_all(s, &out[0], L);  // NOT c_str(), NOT data() in C++14
}

void ChatServer::closeSocket(SOCKET& s) {
    if (s != INVALID_SOCKET) {
        ::shutdown(s, SD_BOTH);
        closesocket(s);
        s = INVALID_SOCKET;
    }
}

int ChatServer::run(unsigned short port, int capacity, char cmdChar) {
    cmd_ = cmdChar;

    if (startup() != 0) {
        std::cerr << "WSAStartup failed\n";
        return 1;
    }

    listen_ = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listen_ == INVALID_SOCKET) {
        std::cerr << "socket() failed\n";
        shutdown_winsock();
        return 2;
    }

    BOOL yes = TRUE;
    setsockopt(listen_, SOL_SOCKET, SO_REUSEADDR, (const char*)&yes, sizeof(yes));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.S_un.S_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(port);

    if (bind(listen_, (sockaddr*)&addr, sizeof(addr)) == SOCKET_ERROR) {
        std::cerr << "bind failed: " << WSAGetLastError() << "\n";
        closeSocket(listen_);
        shutdown_winsock();
        return 3;
    }
    if (listen(listen_, SOMAXCONN) == SOCKET_ERROR) {
        std::cerr << "listen failed: " << WSAGetLastError() << "\n";
        closeSocket(listen_);
        shutdown_winsock();
        return 4;
    }

    std::cout << "Listening on " << port << "  capacity=" << capacity << "  cmd='" << cmd_ << "'\n";

    while (true) {
        fd_set rfds; FD_ZERO(&rfds);
        FD_SET(listen_, &rfds);
        SOCKET maxfd = listen_;

        for (auto& c : clients_) {
            FD_SET(c.s, &rfds);
            if (c.s > maxfd) maxfd = c.s;
        }

        int n = select((int)maxfd + 1, &rfds, nullptr, nullptr, nullptr);
        if (n == SOCKET_ERROR) {
            std::cerr << "select(): " << WSAGetLastError() << "\n";
            break;
        }

        // New connection ready?
        if (FD_ISSET(listen_, &rfds)) {
            sockaddr_in peer{}; int plen = sizeof(peer);
            SOCKET cs = accept(listen_, (sockaddr*)&peer, &plen);
            if (cs != INVALID_SOCKET) {
                if ((int)clients_.size() >= capacity) {
                    sendFramed(cs, "Server full, try later.", 23);
                    closeSocket(cs);
                }
                else {
                    Client c; c.s = cs;
                    clients_.push_back(c);
                    std::string hello = std::string("Welcome. Register with: ") + cmd_ + "register <user> <pass>";
                    sendFramed(c.s, hello.c_str(), (int)hello.size());
                }
            }
        }

        // Handle readable clients
        for (size_t i = 0; i < clients_.size();) {
            Client& c = clients_[i];
            bool advance = true;

            if (FD_ISSET(c.s, &rfds)) {
                std::string msg;
                int r = recvFramed(c.s, msg);
                if (r == 0) {
                    std::cout << "[disconnect] " << (c.registered ? c.username : "(unregistered)") << "\n";
                    closeSocket(c.s);
                    clients_.erase(clients_.begin() + i);
                    advance = false;
                }
                else if (r < 0) {
                    std::cerr << "recv error: " << WSAGetLastError() << "\n";
                    closeSocket(c.s);
                    clients_.erase(clients_.begin() + i);
                    advance = false;
                }
                else {
                    // Command or chat
                    if (!msg.empty() && msg[0] == cmd_) {
                        // /register user pass
                        size_t p1 = msg.find(' ');
                        if (p1 == std::string::npos) {
                            sendFramed(c.s, "400 BAD_COMMAND", 15);
                        }
                        else {
                            std::string cmd = msg.substr(1, p1 - 1);
                            size_t p2 = msg.find(' ', p1 + 1);
                            if (cmd == "register" && p2 != std::string::npos) {
                                std::string user = msg.substr(p1 + 1, p2 - (p1 + 1));
                                std::string pass = msg.substr(p2 + 1);
                                if (users_.count(user)) {
                                    sendFramed(c.s, "409 USER_EXISTS", 15);
                                }
                                else {
                                    users_[user] = pass; // Phase 1: in-memory only
                                    c.registered = true; c.username = user;
                                    sendFramed(c.s, "200 REGISTERED", 14);
                                }
                            }
                            else {
                                sendFramed(c.s, "400 BAD_COMMAND", 15);
                            }
                        }
                    }
                    else {
                        // Broadcast to all connected clients
                        std::string from = c.registered ? c.username : "anon";
                        std::string line = from + ": " + msg;
                        for (auto& t : clients_) sendFramed(t.s, line.c_str(), (int)line.size());
                    }
                }
            }
            if (advance) ++i;
        }
    }

    for (auto& c : clients_) closeSocket(c.s);
    closeSocket(listen_);
    shutdown_winsock();
    return 0;
}