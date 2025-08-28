#pragma once
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "Ws2_32.lib")
#include <stdint.h>

// Winsock lifecycle
inline int startup() {
    WSADATA wsa{};
    // Must be called before any Winsock API is used.
    return WSAStartup(MAKEWORD(2, 2), &wsa);
}
inline int shutdown_winsock() { return WSACleanup(); }

// Robust send: loop until all bytes are sent (TCP can short-send).
inline int send_all(SOCKET s, const char* buf, int len) {
    int sent = 0;
    while (sent < len) {
        int n = send(s, buf + sent, len - sent, 0);
        if (n <= 0) return n; // error or closed
        sent += n;
    }
    return sent;
}

// Robust recv: loop until exactly len bytes are read.
inline int recv_all(SOCKET s, char* buf, int len) {
    int got = 0;
    while (got < len) {
        int n = recv(s, buf + got, len - got, 0);
        if (n == 0)  return 0; // peer closed
        if (n < 0)  return n; // error
        got += n;
    }
    return got;
}