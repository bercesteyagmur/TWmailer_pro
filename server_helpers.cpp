#include "server_helpers.h"
#include <fstream>
#include <algorithm>
#include <cctype>
#include <unistd.h> // read(), write(), close(), etc.

namespace fs = std::filesystem;

// This function collects all message files for a given receiver.
// It searches inside mail_spool/<receiver>/<sender>/ directories,
// sorts them, and returns a list of all message file paths.
std::vector<fs::path> ServerHelper::collect_messages_for_receiver(
    const fs::path &mail_dir_path, const std::string &receiver)
{
    std::vector<fs::path> files;

    // Path to the receiver's mailbox directory
    fs::path receiver_dir = fs::path(mail_dir_path) / receiver;
    if (!fs::exists(receiver_dir))
        return files;

    std::vector<fs::path> sender_dirs;

    // Collect all sender subdirectories (each sender has its own folder)
    for (const auto &entry : fs::directory_iterator(receiver_dir))
    {
        if (entry.is_directory())
            sender_dirs.push_back(entry.path());
    }

    // Sort sender directories alphabetically
    std::sort(sender_dirs.begin(), sender_dirs.end());

    // For each sender directory, collect all message files
    for (const auto &sdir : sender_dirs)
    {
        std::vector<fs::path> per_sender_files;
        for (const auto &msg : fs::directory_iterator(sdir))
        {
            if (msg.is_regular_file())
                per_sender_files.push_back(msg.path());
        }

        // Sort message files
        std::sort(per_sender_files.begin(), per_sender_files.end());

        // Append these files to the final result list
        files.insert(files.end(), per_sender_files.begin(), per_sender_files.end());
    }
    return files;
}

bool ServerHelper::parse_message_file(const fs::path &file_path,
                                      std::string &sender,
                                      std::string &receiver,
                                      std::string &subject,
                                      std::string &message)
{
    std::ifstream in(file_path);
    if (!in.is_open())
        return false;

    std::string line;
    bool in_message = false;
    message.clear();

    while (std::getline(in, line))
    {
        if (!in_message)
        {
            if (line.rfind("Sender:", 0) == 0) //line starts with "Sender:"
            {
                sender = line.substr(7); // extract text after "Sender:"
                if (!sender.empty() && sender.front() == ' ')
                    sender.erase(0, 1); //removes leading spaces if they exist
            }
            else if (line.rfind("Receiver:", 0) == 0)
            {
                receiver = line.substr(9);
                if (!receiver.empty() && receiver.front() == ' ')
                    receiver.erase(0, 1);
            }
            else if (line.rfind("Subject:", 0) == 0)
            {
                subject = line.substr(8);
                if (!subject.empty() && subject.front() == ' ')
                    subject.erase(0, 1);
            }
            else if (line == "Message:" || line == "Message:\r")
            {
                in_message = true;
            }
        }
        else
        {
            message += line + "\n";
        }
    }

    return !sender.empty() && !receiver.empty();
}

// This function counts existing mail files in the given directory
// and returns the next available ID for a new message file.
int ServerHelper::find_next_global_id(std::filesystem::path receiver_dir)
{

    if (!std::filesystem::exists(receiver_dir))
    {
        return 1;
    }

    int count = 0;

    for (const auto &sender_dir : std::filesystem::directory_iterator(receiver_dir))
    {
        if (!sender_dir.is_directory())
        {
            continue;
        }
        for (const auto &msg_file : std::filesystem::directory_iterator(sender_dir.path()))
        {
            if (msg_file.is_regular_file())
            {
                count++;
            }
        }
    }

    return count + 1;
}

void ServerHelper::store_message(const std::filesystem::path &mail_dir_path,
                                 const std::string &receiver, // current user
                                 const std::string &sender,   // message receiver
                                 const std::string &subject,
                                 const std::string &message)
{

    // Base mail dir
    if (!fs::exists(mail_dir_path))
    {
        fs::create_directories(mail_dir_path);
    }

    // mails/<receiver>/
    fs::path receiver_dir = mail_dir_path / receiver;

    if (!fs::exists(receiver_dir))
    {
        fs::create_directories(receiver_dir);
    }

    // mails/<receiver>/<sender>/
    fs::path sender_dir = receiver_dir / sender;
    if (!fs::exists(sender_dir))
    {
        fs::create_directories(sender_dir);
    }

    // global ID
    int id = find_next_global_id(receiver_dir);

    fs::path file_path = sender_dir / ("mail_" + std::to_string(id) + ".txt");

    std::ofstream file(file_path);
    if (!file.is_open())
    {
        perror("File cannot be opened.");
        exit(1);
    }
    std::string content = "Sender: " + sender + "\n" +
                          "Receiver: " + receiver + "\n" +
                          "Subject: " + subject + "\n" +
                          "Message:\n" + message;
    file << content;
    file.close();
}

ssize_t ServerHelper::my_read(int fd, char *ptr)
{
    static int read_cnt = 0;
    static char *read_ptr;
    static char read_buf[1024];

    if (read_cnt <= 0)
    {
    again:
        if ((read_cnt = read(fd, read_buf, sizeof(read_buf))) < 0)
        {
            if (errno == EINTR)
                goto again;
            return -1;
        }
        else if (read_cnt == 0)
            return 0;
        read_ptr = read_buf;
    }

    read_cnt--;
    *ptr = *read_ptr++;
    return 1;
}

ssize_t ServerHelper::readline(int fd, void *vptr, size_t maxlen)
{
    ssize_t n, rc;
    char c, *ptr;
    ptr = (char *)vptr;
    for (n = 1; n < static_cast<ssize_t>(maxlen); ++n)
    {
        if ((rc = my_read(fd, &c)) == 1)
        {
            *ptr++ = c;
            if (c == '\n')
                break;
        }
        else if (rc == 0)
        {
            if (n == 1)
                return 0;
            else
                break;
        }
        else
            return -1;
    }
    *ptr = 0;
    return n;
}