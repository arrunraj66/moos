/*
 * ============================================================================
 * File        : publisher.cpp
 * Project     : MY_MOOSDB
 *
 * Purpose:
 *     This program connects to MY_MOOSDB and publishes one message.
 *
 * Example:
 *
 *     PUBLISH GPS_X 100
 *
 * Data flow:
 *
 *     publisher
 *         |
 *         | Unix Domain Socket
 *         v
 *     MY_MOOSDB
 *         |
 *         v
 *     database
 *
 * ============================================================================
 */


/*
 * Provides:
 *
 *     socket()
 *     connect()
 */
#include <sys/socket.h>


/*
 * Provides:
 *
 *     sockaddr_un
 */
#include <sys/un.h>


/*
 * Provides:
 *
 *     close()
 *     write()
 */
#include <unistd.h>


/*
 * Provides:
 *
 *     strncpy()
 */
#include <cstring>


/*
 * Provides:
 *
 *     std::cout
 *     std::cerr
 */
#include <iostream>


/*
 * Provides:
 *
 *     std::string
 */
#include <string>


/*
 * This must be the same socket path used by MY_MOOSDB.
 */
static const char *SOCKET_PATH =
    "/tmp/my_moosdb.sock";


/*
 * ============================================================================
 * MAIN
 * ============================================================================
 */
int main()
{
    /*
     * ========================================================================
     * 1. CREATE SOCKET
     * ========================================================================
     *
     * We create a Unix Domain Socket.
     *
     * This socket will allow this publisher process to communicate
     * with MY_MOOSDB.
     */
    int client_fd = socket(
        AF_UNIX,
        SOCK_STREAM,
        0
    );


    /*
     * Check whether socket creation failed.
     */
    if (client_fd < 0)
    {
        perror("socket");
        return 1;
    }


    /*
     * ========================================================================
     * 2. CREATE SERVER ADDRESS
     * ========================================================================
     *
     * We need to tell connect() where MY_MOOSDB is located.
     */
    sockaddr_un address{};


    /*
     * Tell Linux this is a Unix Domain Socket address.
     */
    address.sun_family = AF_UNIX;


    /*
     * Put the server socket path into the address.
     */
    std::strncpy(
        address.sun_path,
        SOCKET_PATH,
        sizeof(address.sun_path) - 1
    );


    /*
     * ========================================================================
     * 3. CONNECT TO MY_MOOSDB
     * ========================================================================
     *
     * This is the important operation.
     *
     * Before:
     *
     *     publisher
     *
     * After:
     *
     *     publisher <------> MY_MOOSDB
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
     * 4. CREATE OUR MESSAGE
     * ========================================================================
     *
     * This is our simple application-level protocol:
     *
     *     PUBLISH <topic> <value>
     *
     * Example:
     *
     *     PUBLISH GPS_X 100
     */
    std::string message =
        "PUBLISH GPS_X 200\n";


    /*
     * ========================================================================
     * 5. SEND MESSAGE
     * ========================================================================
     *
     * write()
     *
     * sends our message through the Unix Domain Socket.
     *
     * Data flow:
     *
     *     publisher
     *         |
     *         | PUBLISH GPS_X 100
     *         v
     *     Unix Socket
     *         |
     *         v
     *     MY_MOOSDB
     */
    write(
        client_fd,
        message.c_str(),
        message.size()
    );


    /*
     * Tell the user that the message was sent.
     */
    std::cout
        << "Published: "
        << message;


    /*
     * ========================================================================
     * 6. CLOSE CONNECTION
     * ========================================================================
     *
     * Our Version 1 protocol uses one connection for one operation.
     *
     * Later, subscribers will keep their connection open.
     */
    close(client_fd);


    /*
     * Program completed successfully.
     */
    return 0;
}