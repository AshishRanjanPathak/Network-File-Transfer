#ifndef CLIENT_H
#define CLIENT_H

#include <iostream>
#include <string>
#include <cstring>
#include <unistd.h>
#include <arpa/inet.h>
#include <fstream>

class Client {
private:
    int sock;
    struct sockaddr_in serv_addr;
    const int PORT = 8050;

public:
    Client();
    ~Client();
    bool connect_to_server();
    bool authenticate();
    void send_file();
    void receive_file();
};

#endif
