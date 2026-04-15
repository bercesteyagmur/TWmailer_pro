#include "server.h"
#include <vector>
#include <algorithm>

namespace fs = std::filesystem;

// This constructor creates the server socket and prepares the address for binding.
Server::Server(int port, std::string mail_dir_path) : port(port), mail_dir_path(mail_dir_path)
{
    // Create a TCP socket
    listening_socket_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (listening_socket_fd < 0)
    {
        perror("Socket creation failed");
        exit(EXIT_FAILURE);
    }

    // Set up the server address structure
    memset(&server_address, 0, sizeof(server_address));
    server_address.sin_family = AF_INET;
    server_address.sin_port = htons(port);
    server_address.sin_addr.s_addr = htonl(INADDR_ANY);
}

Server::~Server()
{
    close_sockets();
}

// This function is called when the server should stop (for example, on Ctrl+C).
// It closes both the listening and client sockets safely.
void Server::request_abort()
{
    abortRequested = true;
    std::cout << "Abort requested, closing listening socket...\n";

    close_sockets();
}

// Attempt to bind the listening socket to the configured IP/port.
// This associates the socket file descriptor with the server_address struct.
void Server::bind_socket()
{
    if (bind(listening_socket_fd, (struct sockaddr *)&server_address, sizeof(server_address)) == 0)
    {
        std::cout << "Bind is succesful " << std::endl;
    }
    else
    {
        perror("Bind failed");
        close(listening_socket_fd);
        exit(EXIT_FAILURE);
    }
}

// Start listening for incoming connections
void Server::listen_socket()
{
    if (listen(listening_socket_fd, 5) == 0)
    {
        std::cout << "Server is listening on port " << port << std::endl;
    }
    else
    {
        perror("Listening was failed");
        close(listening_socket_fd);
        exit(EXIT_FAILURE);
    }
}

void Server::accept_and_run()
{
    // while true keeps the server running indefinitely, accepting and handling clients one after another.
    do
    {
        clilen = sizeof(client_address);
        memset(&client_address, 0, sizeof(client_address));
        int client_fd = accept(listening_socket_fd, (struct sockaddr *)&client_address, &clilen);

        if (client_fd == -1)
        {
            if (abortRequested)
            {
                std::cout << "Server aborted by signal.\n";
                break;
            }
            perror("accept failed");
            continue;
        }

        std::cout << "New client connected, fd = " << client_fd << "\n";

        // Handle each client in a separate detached thread
        std::thread(&Server::client_session, this, client_fd).detach();

        // in process_quit function, abortrequested is adjusting as true
    } while (!abortRequested);

    close_sockets();
}

void Server::client_session(int client_fd)
{
    process_commands(client_fd);

    // Close the client socket when done
    shutdown(client_fd, SHUT_RDWR); // gracefully shut down read and write on socket
    close(client_fd);

    std::cout << "Client session ended, fd = " << client_fd << "\n";
}

void Server::close_sockets()
{
    if (listening_socket_fd >= 0)
    {
        shutdown(listening_socket_fd, SHUT_RDWR);
        close(listening_socket_fd);
        listening_socket_fd = -1;
    }
}

void Server::process_login(int client_fd, char buffer[BUFSIZE])
{

    // Read username sent by the client
    helper.readline(client_fd, buffer, BUFSIZE);
    std::string username = buffer;
    username.pop_back();

    // Read password sent by the client
    helper.readline(client_fd, buffer, BUFSIZE);
    std::string password = buffer;
    password.pop_back();

    // Validate login credentials using LDAP
    if (!ldap_login(username, password))
    {
        server_respond(client_fd, "ERR\n");
        return;
    }

    logged_in_users[client_fd] = username;

    server_respond(client_fd, "OK\n");
    std::cout << "LDAP LOGIN success for user: " << username << std::endl;
}

bool Server::is_logged_in(int client_fd)
{
    // Iterate through the map of logged-in users
    for (const auto &map_entry : logged_in_users)
    {
        // Check if the client file descriptor exists
        if (map_entry.first == client_fd)
        {
            return true;
        }
    }
    return false;
}

void Server::process_commands(int client_fd)
{
    char buffer[BUFSIZE];
    while (true)
    {
        // for debugging - std::cout << "[DEBUG] connected_client_fd = " << connected_client_fd << std::endl;
        //  Read first command line from the client
        ssize_t n = helper.readline(client_fd, buffer, BUFSIZE);

        if (n == 0)
        {
            std::cout << "Client closed connection.\n";
            break; // end session (when client presses STRG + C)
        }

        if (n < 0)
        {
            perror("Error reading command from client");
            break;
        }
        std::string command(buffer);
        command.pop_back();

        if (command == "LOGIN")
        {
            process_login(client_fd, buffer);
        }

        else if (command == "SEND")
        {
            process_send(client_fd, buffer);
        }

        else if (command == "LIST")
        {
            process_list(client_fd, buffer);
        }
        else if (command == "READ")
        {
            process_read(client_fd, buffer);
        }
        else if (command == "DEL")
        {
            process_delete(client_fd, buffer);
        }
        else if (command == "QUIT")
        {
            process_quit(client_fd, buffer);
            break;
        }
        else
        {
            std::cout << "Unknown command:s" << buffer << std::endl;
        }
    }
}

// This function receives a new message from the client and stores it.
void Server::process_send(int client_fd, char *buffer)
{
    std::string sender = logged_in_users[client_fd];
    std::string receiver, subject, message, line;

    // number of bytes read or written -1 on error

    // --- RECEIVER ---
    if (helper.readline(client_fd, buffer, BUFSIZE) <= 0)
    {
        server_respond(client_fd, "ERR\n");
        return;
    }
    receiver = buffer;
    if (receiver.back() == '\n')
    {
        receiver.pop_back();
    }

    // --- SUBJECT ---
    if (helper.readline(client_fd, buffer, BUFSIZE) <= 0)
    {
        server_respond(client_fd, "ERR\n");
        return;
    }
    subject = buffer;

    // --- MESSAGE BODY ---
    while (true)
    {
        if (helper.readline(client_fd, buffer, BUFSIZE) <= 0)
        {
            server_respond(client_fd, "ERR\n");
            return;
        }
        std::string line;
        line = buffer;

        // Read the message body until a line with '.' is received
        if (line == ".\n")
        {
            break;
        }
        message += line;
    }
    // --- STORE ---
    {
        std::lock_guard<std::mutex> lock(mail_dir_mutex);
        helper.store_message(mail_dir_path, receiver, sender, subject, message);
    }

    server_respond(client_fd, "OK\n");
}

// Lists all messages for the logged-in user by scanning their mail directory
void Server::process_list(int client_fd, char *buffer)
{
    // receiver = loggedin user
    std::string receiver = logged_in_users[client_fd];

    int count = 0;
    std::string subjects;
    bool server_response_check = true;

    {
        // mutex starts here to prevent concurrent access to mail directory
        std::lock_guard<std::mutex> lock(mail_dir_mutex);

        fs::path receiver_dir = fs::path(mail_dir_path) / receiver;
        if (!fs::exists(receiver_dir))
        {
            server_response_check = false;
        }
        else
        {
            for (const auto &sender_dir : fs::directory_iterator(receiver_dir))
            {
                for (const auto &message_file : fs::directory_iterator(sender_dir.path()))
                {
                    std::ifstream msg_file(message_file.path());
                    std::string line;
                    while (std::getline(msg_file, line))
                    {
                        if (line.substr(0, 8) == "Subject:")
                        {
                            subjects += line + "\n";
                            count++;
                            break;
                        }
                    }
                }
            }
        }
        // mutex ends here
    }

    // server_response_check outside of mutex, no server calls inside to avoid blocking
    if (!server_response_check)
    {
        server_respond(client_fd, "0\n");
        return;
    }

    server_respond(client_fd, std::to_string(count) + "\n" + subjects);
}

// process_quit only logs, in client.cpp the handle_quit function closes the client file descriptor
void Server::process_quit(int client_fd, char *buffer)
{
    std::cout << "Client requested QUIT.\n";
}

//reads a specific message from the logged in user's inbox
void Server::process_read(int client_fd, char *buffer)
{
    // READ\n <Username>\n <Message-Number>\n

    std::string receiver = logged_in_users[client_fd];

    if (helper.readline(client_fd, buffer, BUFSIZE) <= 0)
    {
        server_respond(client_fd, "ERR\n");
        return;
    }

    std::string msgnum_str = buffer;
    if (!msgnum_str.empty() && msgnum_str.back() == '\n')
        msgnum_str.pop_back();

    int msgnum = 0;
    try
    {
        msgnum = std::stoi(msgnum_str);
    }
    catch (const std::invalid_argument &)
    {
        server_respond(client_fd, "ERR\n");
        return;
    }
    catch (const std::out_of_range &)
    {
        server_respond(client_fd, "ERR\n");
        return;
    }

    std::string out;
    bool server_response_check = true;

    {
        // mutex starts here
        std::lock_guard<std::mutex> lock(mail_dir_mutex);

        auto files = helper.collect_messages_for_receiver(mail_dir_path, receiver);

        // check lower + upper bounds
        if (msgnum <= 0 || msgnum > static_cast<int>(files.size()))
        {
            server_response_check = false;
        }
        else
        {
            //(msgnum - 1) because vector index starts at 0!.. and msgnum entered by client starts at 1
            const fs::path &target = files[static_cast<size_t>(msgnum - 1)];

            std::string sender, parsed_receiver, subject, message;
            if (!helper.parse_message_file(target, sender, parsed_receiver, subject, message))
            {
                server_response_check = false;
            }
            else
            {
                out = "OK\n";
                out += sender + "\n";
                out += receiver + "\n";
                out += subject + "\n";
                out += message;
                if (out.size() < 2 || out.substr(out.size() - 2) != ".\n")
                    out += ".\n";
            }
        }
        // mutex ends here
    }

    // server_response_check outside of mutex, no server calls inside to avoid blocking
    if (!server_response_check)
    {
        server_respond(client_fd, "ERR\n");
        return;
    }

    server_respond(client_fd, out);
}

void Server::process_delete(int client_fd, char *buffer)
{
    // DEL\n <Username>\n <Message-Number>\n
    std::string receiver = logged_in_users[client_fd];

    // msg number
    if (helper.readline(client_fd, buffer, BUFSIZE) <= 0)
    {
        server_respond(client_fd, "ERR\n");
        return;
    }
    
    std::string msgnum_str = buffer;
    if (!msgnum_str.empty() && msgnum_str.back() == '\n')
        msgnum_str.pop_back();

    int msgnum = 0;

    try
    {
        msgnum = std::stoi(msgnum_str);
    }
    catch (const std::invalid_argument &)
    {
        server_respond(client_fd, "ERR\n");
        return;
    }
    catch (const std::out_of_range &)
    {
        server_respond(client_fd, "ERR\n");
        return;
    }

    bool server_response_check = true;

    {
        std::lock_guard<std::mutex> lock(mail_dir_mutex);

        auto files = helper.collect_messages_for_receiver(mail_dir_path, receiver);

        if (msgnum <= 0 || msgnum > static_cast<int>(files.size()))
        {
            server_response_check = false;
        }
        else
        {
            const std::filesystem::path &target = files[static_cast<size_t>(msgnum - 1)];
            std::error_code ec;
            std::filesystem::remove(target, ec);
            if (ec)
            {
                server_response_check = false;
            }
            else
            {
                // remove empty sender subdir
                auto parent = target.parent_path();
                if (std::filesystem::exists(parent) && std::filesystem::is_empty(parent))
                {
                    std::filesystem::remove(parent, ec);
                }
            }
        }
        // mutex released here
    }

    if (!server_response_check)
    {
        server_respond(client_fd, "ERR\n");
        return;
    }

    server_respond(client_fd, "OK\n");
}

// This function sends a response string back to the client.
// It uses the send() system call to write data to the connected socket.
void Server::server_respond(int client_fd, std::string response)
{
    // send() transmits data through the connected TCP socket
    send(client_fd, response.c_str(), response.length(), 0);
}
