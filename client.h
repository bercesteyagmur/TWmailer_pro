#ifndef CLIENT_H
#define CLIENT_H

#include <string>
#include <iostream>
#include <string>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <cstring>

#define BUFSIZE 1500

class Client
{
private:
    int client_socket_fd;
    std::string server_ip;
    int server_port;
    struct sockaddr_in server_address;

public:
    Client(std::string ip, int port);
    ~Client();

    bool server_disconnected = false; // for checking if client is still connected to the server, is server still there

    bool create_socket();
    void setup_server_address();
    bool connect_to_server();
    void send_commands(std::string command);
    std::string receive_response();
    bool is_valid_username(std::string name);
    std::string read_multi_messages();

    bool handle_login();
    void handle_send();
    void handle_list();
    void handle_read();
    void handle_delete();
    void handle_quit();
};

#endif // CLIENT_H
