#include "client.h"

int main(int argc, char *argv[])
{

    if (argc != 3)
    {
        std::cout << "Error: Missing arguments.\n"
                  << "Usage: ./twmailer-client <server_ip> <server_port>\n"
                  << "Example: ./twmailer-client 127.0.0.1 6000\n";
        return 1;
    }

    std::string server_ip = argv[1];
    int server_port = std::stoi(argv[2]);

    if (server_port <= 1024 || server_port > 65535)
    {
        std::cout << "Invalid port number. Must be between 1025 and 65535.\n";
        return 1;
    }

    Client client(server_ip, server_port);

    if (!client.create_socket())
    {
        return 1;
    }

    client.setup_server_address();

    if (!client.connect_to_server())
    {
        return 1;
    }

    bool logged_in = false;

    // let user give the command
    while (!client.server_disconnected)
    {
        std::string command;

        if (!logged_in)
        {
            std::cout << "LOGIN IS REQUIRED TO TYPE COMMANDS\n"
                      << "Allowed commands: LOGIN, QUIT\n";
            std::cout << "> ";
        }
        else
        {
            std::cout << "Give a command (SEND, LIST, DEL, READ, QUIT): ";
        }

        if (!std::getline(std::cin, command))
        {
            break;
        }

        if (command == "QUIT")
        {
            client.handle_quit();
            break;
        }

        // not logged in yet - only LOGIN or QUIT possible
        if (!logged_in)
        {
            if (command == "LOGIN")
            {
                if (client.handle_login())
                {
                    logged_in = true;
                }
                else
                {
                    std::cout << "LOGIN FAILED\n";
                }
            }
            else
            {
                std::cout << "Only LOGIN or QUIT allowed before login.\n";
            }

            continue;
        }

        // logged_in = true, all other options are available
        if (command == "SEND")
        {
            client.handle_send();
        }
        else if (command == "LIST")
        {
            client.handle_list();
        }
        else if (command == "READ")
        {
            client.handle_read();
        }
        else if (command == "DEL")
        {
            client.handle_delete();
        }
        else
        {
            std::cout << "Invalid command." << std::endl;
        }
    }

    return 0;
}