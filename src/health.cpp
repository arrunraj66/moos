/*
 * ============================================================================
 * File        : health.cpp
 * Project     : MY_MOOSDB
 *
 * Purpose:
 *     Connects to MY_MOOSDB and sends a HEALTH check command.
 *
 *     Returns 0 if the server is healthy ("OK\n" received).
 *     Returns 1 if the server is unhealthy or unresponsive.
 *
 * ============================================================================
 */

#include <sys/socket.h>
#include <sys/un.h>

#include <unistd.h>

#include <cstring>
#include <iostream>
#include <string>

/*
 * Same Unix Domain Socket used by MY_MOOSDB.
 */
static const char *SOCKET_PATH = "/tmp/my_moosdb.sock";

int main()
{
    /*
     * 1. CREATE SOCKET
     */
    int client_fd = socket(AF_UNIX, SOCK_STREAM, 0);

    if (client_fd < 0)
    {
        perror("socket");
        return 1;
    }

    /*
     * 2. CREATE SERVER ADDRESS
     */
    sockaddr_un address{};
    address.sun_family = AF_UNIX;
    std::strncpy(address.sun_path, SOCKET_PATH, sizeof(address.sun_path) - 1);

    /*
     * 3. CONNECT TO MY_MOOSDB
     */
    if (connect(client_fd, reinterpret_cast<sockaddr *>(&address), sizeof(address)) < 0)
    {
        std::cerr << "Failed to connect to MY_MOOSDB\n";
        close(client_fd);
        return 1;
    }

    /*
     * 4. CREATE HEALTH COMMAND
     */
    std::string message = "HEALTH\n";

    /*
     * 5. SEND REQUEST
     */
    write(client_fd, message.c_str(), message.size());

    /*
     * 6. WAIT FOR DATABASE RESPONSE
     */
    char buffer[1024]{};
    ssize_t bytes = read(client_fd, buffer, sizeof(buffer) - 1);

    /*
     * 7. CLOSE CONNECTION
     */
    close(client_fd);

    /*
     * 8. CHECK RESPONSE
     */
    if (bytes > 0)
    {
        buffer[bytes] = '\0';
        std::string response(buffer);
        if (response == "OK\n")
        {
            std::cout << "Server is healthy\n";
            return 0;
        }
        else
        {
            std::cerr << "Unexpected response: " << response;
            return 1;
        }
    }
    else
    {
        std::cerr << "No response from server\n";
        return 1;
    }
}
