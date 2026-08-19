/*
 * ============================================================================
 * File        : subscriber.cpp
 * Project     : MY_MOOSDB
 *
 * Purpose:
 *
 *     Connect to MY_MOOSDB and subscribe to a topic.
 *
 *     Example:
 *
 *         SUBSCRIBE GPS_X
 *
 *     After subscribing, the program keeps the socket open
 *     and waits for messages from MY_MOOSDB.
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
 * Unix Domain Socket used by MY_MOOSDB.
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
     * 4. SEND SUBSCRIBE COMMAND
     * ========================================================================
     *
     * We tell MY_MOOSDB:
     *
     *     "I am interested in GPS_X."
     */

    std::string message =
        "SUBSCRIBE GPS_X\n";


    /*
     * Send subscription request.
     */
    write(
        client_fd,
        message.c_str(),
        message.size()
    );


    /*
     * Tell user that subscription was requested.
     */
    std::cout
        << "Subscribed to GPS_X\n";


    /*
     * ========================================================================
     * 5. KEEP CONNECTION OPEN
     * ========================================================================
     *
     * This is VERY important.
     *
     * We do NOT call close().
     *
     * The subscriber must stay connected so that MY_MOOSDB
     * can send future messages to us.
     */


    while (true)
    {
        /*
         * Buffer used to receive messages.
         */
        char buffer[1024]{};


        /*
         * Wait for MY_MOOSDB to send something.
         *
         * read() blocks here until data arrives.
         */
        ssize_t bytes =
            read(
                client_fd,
                buffer,
                sizeof(buffer) - 1
            );


        /*
         * Check whether data was received.
         */
        if (bytes > 0)
        {
            /*
             * Terminate received string.
             */
            buffer[bytes] = '\0';


            /*
             * Display the message.
             */
            std::cout
                << "Received update: "
                << buffer;
        }


        /*
         * If bytes == 0:
         *
         * The server closed the connection.
         */
        else if (bytes == 0)
        {
            std::cout
                << "MY_MOOSDB disconnected\n";

            break;
        }


        /*
         * If bytes < 0:
         *
         * Some socket error occurred.
         */
        else
        {
            perror("read");
            break;
        }
    }


    /*
     * ========================================================================
     * 6. CLOSE CONNECTION
     * ========================================================================
     */

    close(client_fd);


    return 0;
}