/*
 * ============================================================================
 * File        : reader.cpp
 * Project     : MY_MOOSDB
 *
 * Purpose:
 *     Read a value from MY_MOOSDB.
 *
 *     This program sends:
 *
 *         GET GPS_X
 *
 *     and waits for the database response.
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
static const char *SOCKET_PATH =
    "/tmp/my_moosdb.sock";


int main()
{
    /*
     * ========================================================================
     * 1. CREATE SOCKET
     * ========================================================================
     */

    int client_fd = socket(
        AF_UNIX,
        SOCK_STREAM,
        0
    );

    if (client_fd < 0)
    {
        perror("socket");
        return 1;
    }


    /*
     * ========================================================================
     * 2. CREATE SERVER ADDRESS
     * ========================================================================
     */

    sockaddr_un address{};

    address.sun_family = AF_UNIX;

    std::strncpy(
        address.sun_path,
        SOCKET_PATH,
        sizeof(address.sun_path) - 1
    );


    /*
     * ========================================================================
     * 3. CONNECT TO MY_MOOSDB
     * ========================================================================
     */

    if (connect(
            client_fd,
            reinterpret_cast<sockaddr *>(&address),
            sizeof(address)) < 0)
    {
        perror("connect");

        close(client_fd);

        return 1;
    }


    /*
     * ========================================================================
     * 4. CREATE GET COMMAND
     * ========================================================================
     *
     * We ask the database:
     *
     *     GET GPS_X
     */

    std::string message =
        "GET GPS_X\n";


    /*
     * ========================================================================
     * 5. SEND REQUEST
     * ========================================================================
     */

    write(
        client_fd,
        message.c_str(),
        message.size()
    );


    /*
     * Tell the user what we requested.
     */
    std::cout
        << "Requested: "
        << message;


    /*
     * ========================================================================
     * 6. WAIT FOR DATABASE RESPONSE
     * ========================================================================
     */

    char buffer[1024]{};

    ssize_t bytes =
        read(
            client_fd,
            buffer,
            sizeof(buffer) - 1
        );


    /*
     * If the server sent data:
     */
    if (bytes > 0)
    {
        /*
         * Add string terminator.
         */
        buffer[bytes] = '\0';


        /*
         * Print database response.
         */
        std::cout
            << "Database response: "
            << buffer;
    }


    /*
     * ========================================================================
     * 7. CLOSE CONNECTION
     * ========================================================================
     */

    close(client_fd);


    return 0;
}