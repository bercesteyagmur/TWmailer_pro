#include "client.h"
#include <algorithm>

// Initializes the client with the given server IP and port number.
Client::Client(std::string ip, int port) : server_ip(ip), server_port(port) {}

// Closes the client socket when the object is destroyed.
Client::~Client()
{
    close(client_socket_fd);
}

bool Client::create_socket()
{
    // socket(int domain, int type, int protocol); AF_INET = IPv4, SOCK_STREAM = TCP, 0 = Standardprotokoll
    client_socket_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (client_socket_fd == -1)
    {
        perror("Socket creation failed");
        return false;
    }
    std::cout << "Socket created successfully." << std::endl;
    return true;
}

void Client::setup_server_address()
{
    memset(&server_address, 0, sizeof(server_address));
    server_address.sin_family = AF_INET;
    server_address.sin_port = htons(server_port);
    inet_pton(AF_INET, server_ip.c_str(), &server_address.sin_addr);
}

bool Client::connect_to_server()
{
    if (connect(client_socket_fd, (struct sockaddr *)&server_address, sizeof(server_address)) == 0)
    {
        return true;
    }
    else
    {
        perror("Connection failed");
        return false;
    }
}

void Client::send_commands(std::string command)
{
    // ssize_t send(int sockfd, const void *buf, size_t len, int flags);
    ssize_t bytes_sent = send(client_socket_fd, command.c_str(), command.length(), 0);

    if (bytes_sent == -1)
    {
        perror("Send failed");
        exit(1);
    }
}

// This function receives and prints the server's response.
std::string Client::receive_response()
{
    // why do we need char instead of string?
    // Low-level socket APIs such as recv() and send() operate on C-style memory (char)*.
    char buffer[BUFSIZE];
    memset(buffer, 0, BUFSIZE);
    ssize_t bytes_received = recv(client_socket_fd, buffer, BUFSIZE - 1, 0);

    if (bytes_received == 0)
    {
        // recv() waits for data from the server.
        // If recv() returns 0, the server closed the connection.
        std::cerr << "Connection closed by server.\n";
        close(client_socket_fd);
        server_disconnected = true; // flag = true -> to let the client break out of the main loop and end the program
        return "";
    }
    else if (bytes_received < 0)
    {
        // recv() < 0 means an error occurred during the read operation.
        perror("Error reading from socket");
        close(client_socket_fd);
        server_disconnected = true;
        exit(1);
    }

    std::cout << buffer;

    std::string response(buffer);
    return response;
}

bool Client::handle_login()
{
    std::string username;
    std::string password;

    std::cout << "Enter username: ";
    std::getline(std::cin, username);

    std::cout << "Enter password: ";
    system("stty -echo");
    std::getline(std::cin, password);
    system("stty echo");
    std::cout << std::endl;

    std::string credentials = std::string("LOGIN\n") + username + "\n" + password + "\n";

    // Send LOGIN
    send_commands(credentials);

    // Read server response
    std::string resp = receive_response();

    if (resp.substr(0, 2) == "OK")
    {
        return true;
    }
    return false;
}

bool Client::is_valid_username(std::string name)
{
    if (name.size() > 8)
    {
        return false;
    }
    char c;
    for (size_t i = 0; i < name.size(); i++)
    {
        c = name[i];
        if (!std::islower(c) && !std::isdigit(c))
        {
            return false;
        }
    }
    return true;
}

std::string Client::read_multi_messages()
{
    std::string all_message_lines;
    std::string one_line;

    do
    {
        std::getline(std::cin, one_line);
        if (one_line != ".")
        {
            all_message_lines += one_line + "\n";
        }
    } while (one_line != ".");
    return all_message_lines;
}

// -------- COMMANDS --------
void Client::handle_send()
{
    std::string receiver, subject;
    // getline() reads the whole line, including spaces, it reads until newline but std::cin reads until first space

    std::cout << "Enter receiver username: ";
    std::getline(std::cin, receiver);
    if (!is_valid_username(receiver))
    {
        std::cerr << "Invalid receiver username!\n";
        return;
    }
    std::cout << "Enter subject (max 80 characters): ";
    std::getline(std::cin, subject);
    if (subject.size() > 80)
    {
        subject.resize(80);
    }
    std::string message = read_multi_messages();

    /* build protocols SEND structure
     According to the protocol, each part of the SEND command must be sent on a new line
    and readline() only stops reading when it sees a \n character and serves uses readine function*/

    std::string data_and_message = "SEND\n" + receiver + "\n" + subject + "\n" + message + ".\n";
    send_commands(data_and_message);
    receive_response(); // OK\n or ERR\n)
}

// LIST (no username!)
void Client::handle_list()
{
    send_commands("LIST\n");
    receive_response();
}

// READ (only msgnum)
void Client::handle_read()
{
    std::string msgnum_str;
    std::cout << "Enter message number: ";
    std::getline(std::cin, msgnum_str);

    int msgnum = 0;
    msgnum = std::stoi(msgnum_str);

    if (!std::all_of(msgnum_str.begin(), msgnum_str.end(), ::isdigit))
    {
        std::cerr << "Invalid message number.\n";
        return;
    }

    if (msgnum <= 0)
    {
        std::cerr << "Message number must be a positive integer.\n";
        return;
    }

    std::string command = "READ\n" + std::to_string(msgnum) + "\n";
    send_commands(command);
    receive_response();
}

// DEL (only msgnum)
void Client::handle_delete()
{

    std::string msgnum_str;
    std::cout << "Enter message number to delete: ";
    std::getline(std::cin, msgnum_str);

    int msgnum = 0;
    msgnum = std::stoi(msgnum_str);

    // checks if message number is a digit
    if (!std::all_of(msgnum_str.begin(), msgnum_str.end(), ::isdigit))
    {
        std::cerr << "Invalid message number.\n";
        return;
    }

    if (msgnum <= 0)
    {
        std::cerr << "Message number must be a positive integer.\n";
        return;
    }

    std::string command = "DEL\n" + std::to_string(msgnum) + "\n";
    send_commands(command);
    receive_response();
}

// When the client writes QUIT, while loop in process_commands() on server side breaks
// and returns to accept_and_run(), and connected_client_fd is closed.
void Client::handle_quit()
{
    const std::string command = "QUIT\n";
    send_commands(command);
    close(client_socket_fd);
}