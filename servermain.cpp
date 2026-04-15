#include "server.h"
#include <csignal>

// a global pointer is used so the signal handler can access the server instance.
Server *globalServerPtr = nullptr;

// The signalHandler function must be defined outside of main(),
// because it is called directly by OS when a signal occurs (e.g. Ctrl+C).
// To solve this, we use a global pointer that stores the address of the Server object.
void signalHandler(int sig)
{
    if (sig == SIGINT && globalServerPtr)
    {
        globalServerPtr->request_abort();
    }
}

int main(int argc, char *argv[])
{
    int port;
    std::string mail_dir_path;

    if (argc != 3)
    {
        std::cerr << "Error: Missing arguments.\n"
                  << "Usage: ./twmailer-server <port> <directory_path>\n"
                  << "Example: ./twmailer-server 6000 mail_spool/\n"
                  << "Note: Port must be between 1024 and 65535 and directory must end with '/'.\n";
        return 1;
    }

    // Save the directory path
    mail_dir_path = argv[2];

    // Convert the port argument from string to integer
    port = std::stoi(argv[1]);

    if (port <= 1024 || port > 65535)
    {
        std::cerr << "Invalid port number. Must be between 1024 and 65535.\n";
        return 1;
    }

    // Create the Server object with the specified port and directory path
    Server server(port, mail_dir_path);

    // Assign the server instance to the global pointer
    // (so the signal handler can access it)
    globalServerPtr = &server;

    if (std::signal(SIGINT, signalHandler) == SIG_ERR)
    {
        std::cout << "SIGINT cannot be registered\n";
        return 1;
    }

    server.bind_socket();
    server.listen_socket();
    server.accept_and_run();

    return 0;
}