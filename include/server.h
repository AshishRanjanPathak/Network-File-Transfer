#ifndef SERVER_H
#define SERVER_H

#include <iostream>
#include <string>
#include <cstring>
#include <unistd.h>
#include <arpa/inet.h>
#include <fstream>

class Server {
private:
    int server_fd, new_socket;
    struct sockaddr_in address;
    int addrlen;
    const int PORT = 8050;

public:
    Server();
    ~Server();
    bool start();
    bool authenticate_client();
    void receive_file();
    void send_file();

    // Expose socket for main()
    int get_socket() const { return new_socket; }
};

#endif
