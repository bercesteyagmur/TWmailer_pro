#ifndef SERVER_H
#define SERVER_H

#include <iostream>
#include <string>
#include <cstring>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <errno.h>
#include <vector>
#include <thread>
#include <mutex>
#include <map>

#include "server_helpers.h"

#define BUFSIZE 1500

class Server
{

private:
    int listening_socket_fd;
    int port;
    struct sockaddr_in server_address, client_address;
    socklen_t clilen;
    std::string mail_dir_path;
    ServerHelper helper;
    bool abortRequested = false;
    std::mutex mail_dir_mutex; // mutex for locking mail directory operations
    std::map<int, std::string> logged_in_users;

public:
    Server(int port, std::string mail_dir_path);
    ~Server();

    void bind_socket();
    void listen_socket();
    void accept_and_run();
    void client_session(int client_fd);
    void close_sockets();

    void process_commands(int client_fd);
    void process_send(int client_fd, char *buffer);
    void process_list(int client_fd, char *buffer);
    void process_quit(int client_fd, char *buffer);
    void process_read(int client_fd, char *buffer);
    void process_delete(int client_fd, char *buffer);

    void process_login(int client_fd, char buffer[BUFSIZE]);
    bool is_logged_in(int client_fd);

    void server_respond(int client_fd, std::string response);
    void request_abort();
};

bool ldap_login(const std::string &username, const std::string &password);

#endif // SERVER_H