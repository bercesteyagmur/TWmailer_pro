#ifndef SERVER_HELPERS_H
#define SERVER_HELPERS_H

#include <string>
#include <vector>
#include <filesystem>
#include <unistd.h>

class ServerHelper
{
public:
    // Collect all message file paths for a receiver
    std::vector<std::filesystem::path> collect_messages_for_receiver(
        const std::filesystem::path &mail_dir_path,
        const std::string &receiver);

    // Parse a stored message file into fields
    bool parse_message_file(
        const std::filesystem::path &file_path,
        std::string &sender,
        std::string &receiver,
        std::string &subject,
        std::string &message);

    void store_message(const std::filesystem::path &mail_dir_path,
                       const std::string &sender,
                       const std::string &collect_messages_for_receiver,
                       const std::string &subject,
                       const std::string &message);

    int find_next_global_id(std::filesystem::path receiver_dir);

    ssize_t my_read(int fd, char *ptr);
    ssize_t readline(int fd, void *vptr, size_t maxlen);
};

#endif // SERVER_HELPERS_H
