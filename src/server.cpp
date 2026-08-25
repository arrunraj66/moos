/*
 * ============================================================================
 * File        : server.cpp
 * Project     : MY_MOOSDB
 * Version     : 2
 *
 * PURPOSE
 * -------
 *
 * This program is an educational middleware/message broker.
 *
 * It is inspired by the general publish/subscribe architecture used by
 * middleware systems such as MOOS, but this is our own implementation.
 *
 *
 * Supported commands:
 *
 *     PUBLISH <TOPIC> <VALUE>
 *
 *     GET <TOPIC>
 *
 *     SUBSCRIBE <TOPIC>
 *
 *
 * Example:
 *
 *     PUBLISH GPS_X 100
 *
 *     GET GPS_X
 *
 *     SUBSCRIBE GPS_X
 *
 *
 * VERSION 2 FEATURES
 * ------------------
 *
 * 1. Multiple clients
 * 2. One thread per client
 * 3. Persistent subscriber connections
 * 4. Subscription registry
 * 5. Automatic message forwarding
 * 6. Client cleanup
 *
 *
 * Architecture:
 *
 *
 *                         MY_MOOSDB
 *                             |
 *                         accept()
 *                             |
 *          +------------------+------------------+
 *          |                  |                  |
 *          v                  v                  v
 *      Thread 1           Thread 2           Thread 3
 *          |                  |                  |
 *       Publisher          Subscriber          Reader
 *          |                  |                  |
 *          +------------------+------------------+
 *                             |
 *                    +--------+--------+
 *                    |                 |
 *                    v                 v
 *               Message Store    Subscription Registry
 *
 * ============================================================================
 */


/*
 * ============================================================================
 * 1. SYSTEM HEADERS
 * ============================================================================
 */


/*
 * socket()
 * bind()
 * listen()
 * accept()
 */
#include <sys/socket.h>


/*
 * sockaddr_un
 *
 * Structure used by Unix Domain Sockets.
 */
#include <sys/un.h>


/*
 * read()
 * write()
 * close()
 * unlink()
 */
#include <unistd.h>


/*
 * strerror()
 * strncpy()
 */
#include <cstring>


/*
 * std::cout
 * std::cerr
 */
#include <iostream>


/*
 * std::map
 */
#include <map>


/*
 * std::string
 */
#include <string>


/*
 * std::vector
 */
#include <vector>


/*
 * std::thread
 *
 * Used to create a separate thread for each client.
 */
#include <thread>


/*
 * std::mutex
 *
 * Protects shared data structures when multiple threads
 * access them simultaneously.
 */
#include <mutex>
#include <algorithm>

/*
 * ============================================================================
 * 2. SOCKET PATH
 * ============================================================================
 */


/*
 * Unix Domain Socket location.
 *
 * Every client must use this same path to connect to our server.
 */
static const char *SOCKET_PATH =
    "/tmp/my_moosdb.sock";


/*
 * ============================================================================
 * 3. MESSAGE STRUCTURE
 * ============================================================================
 */


/*
 * Represents one piece of data stored in MY_MOOSDB.
 *
 * Currently we only store the value.
 *
 * Later we will add:
 *
 *     timestamp
 *     source
 *     sequence number
 *     type
 *     quality
 */
struct Message
{
    /*
     * Actual value of the message.
     *
     * Example:
     *
     *     GPS_X -> "100"
     */
    std::string value;
};


/*
 * ============================================================================
 * 4. SUBSCRIBER STRUCTURE
 * ============================================================================
 */


/*
 * Represents a connected subscriber.
 *
 * client_fd is the socket used to communicate with
 * that particular client.
 */
struct Subscriber
{
    int client_fd;
};


/*
 * ============================================================================
 * 5. GLOBAL MESSAGE DATABASE
 * ============================================================================
 */


/*
 * Message Store
 *
 *
 * Example:
 *
 *     GPS_X  -> 100
 *     GPS_Y  -> 200
 *     SPEED  -> 5
 *
 *
 * Conceptually:
 *
 *     +-----------------------------+
 *     |       MESSAGE STORE         |
 *     +-------------+---------------+
 *     | Topic       | Value         |
 *     +-------------+---------------+
 *     | GPS_X       | 100           |
 *     | GPS_Y       | 200           |
 *     | SPEED       | 5             |
 *     +-------------+---------------+
 */
std::map<
    std::string,
    Message
> database;


/*
 * ============================================================================
 * 6. SUBSCRIPTION REGISTRY
 * ============================================================================
 */


/*
 * This structure answers the question:
 *
 *
 *     "Who is interested in GPS_X?"
 *
 *
 * Example:
 *
 *
 *     GPS_X
 *       |
 *       +---- client 4
 *       |
 *       +---- client 7
 *
 *
 * In C++:
 *
 *     subscribers["GPS_X"]
 *
 * might contain:
 *
 *     [client 4, client 7]
 */
std::map<
    std::string,
    std::vector<Subscriber>
> subscribers;


/*
 * ============================================================================
 * 7. MUTEX
 * ============================================================================
 */


/*
 * IMPORTANT
 * ---------
 *
 * Multiple client threads can access:
 *
 *     database
 *
 * and:
 *
 *     subscribers
 *
 * at the same time.
 *
 *
 * Example:
 *
 *
 * Thread 1:
 *
 *     PUBLISH GPS_X 100
 *
 *
 * Thread 2:
 *
 *     GET GPS_X
 *
 *
 * Both may access "database".
 *
 *
 * Without protection, this can cause a race condition.
 *
 *
 * std::mutex allows only one thread at a time to modify/read
 * protected shared data.
 */
std::mutex database_mutex;


/*
 * Mutex for the subscription registry.
 */
std::mutex subscribers_mutex;


/*
 * ============================================================================
 * 8. REMOVE SUBSCRIBER
 * ============================================================================
 */


/*
 * When a subscriber disconnects, we must remove its socket
 * from every subscription.
 *
 *
 * Example:
 *
 *
 * Before:
 *
 *     GPS_X -> [client 4, client 7]
 *
 *
 * client 4 disconnects.
 *
 *
 * After:
 *
 *     GPS_X -> [client 7]
 */
void remove_subscriber(
    int client_fd
)
{
    /*
     * Lock subscription registry.
     *
     * Other threads cannot modify subscribers while we are
     * performing this operation.
     */
    std::lock_guard<std::mutex> lock(
        subscribers_mutex
    );


    /*
     * Loop through every topic.
     */
    for (
        auto &entry : subscribers
    )
    {
        /*
         * entry.first
         *
         * = topic name
         *
         *
         * entry.second
         *
         * = vector of subscribers
         */


        /*
         * Reference to subscriber list.
         */
        auto &subscriber_list =
            entry.second;


        /*
         * Remove the client whose file descriptor
         * matches client_fd.
         */
        subscriber_list.erase(
            std::remove_if(
                subscriber_list.begin(),
                subscriber_list.end(),

                [client_fd](
                    const Subscriber &subscriber
                )
                {
                    return subscriber.client_fd
                           == client_fd;
                }
            ),

            subscriber_list.end()
        );
    }
}


/*
 * ============================================================================
 * 9. PUBLISH MESSAGE
 * ============================================================================
 */


/*
 * Store a message and forward it to all subscribers.
 *
 *
 * Example:
 *
 *
 *     PUBLISH GPS_X 100
 *
 *
 * First:
 *
 *     database["GPS_X"] = 100
 *
 *
 * Then:
 *
 *     find subscribers of GPS_X
 *
 *
 * Then:
 *
 *     send 100 to every subscriber.
 */
void publish_message(
    const std::string &topic,
    const std::string &value
)
{
    /*
     * ================================================================
     * STORE MESSAGE
     * ================================================================
     */


    /*
     * Lock database before accessing it.
     */
    {
        std::lock_guard<std::mutex> lock(
            database_mutex
        );


        /*
         * Store the value.
         */
        database[topic].value =
            value;
    }


    /*
     * Display what was stored.
     */
    std::cout
        << "[DATABASE] "
        << topic
        << " = "
        << value
        << "\n";


    /*
     * ================================================================
     * SEND TO SUBSCRIBERS
     * ================================================================
     */


    /*
     * Lock subscription registry.
     */
    std::lock_guard<std::mutex> lock(
        subscribers_mutex
    );


    /*
     * Find the topic in subscription registry.
     */
    auto it =
        subscribers.find(topic);


    /*
     * If nobody subscribed to this topic,
     * there is nothing to send.
     */
    if (it == subscribers.end())
    {
        return;
    }


    /*
     * Construct message that subscribers will receive.
     */
    std::string message =
        topic
        + " = "
        + value
        + "\n";


    /*
     * Send the message to every subscriber.
     */
    for (
        const auto &subscriber :
        it->second
    )
    {
        /*
         * write()
         *
         * sends the update through the subscriber's socket.
         */
        write(
            subscriber.client_fd,
            message.c_str(),
            message.size()
        );
    }
}


/*
 * ============================================================================
 * 10. CLIENT HANDLER
 * ============================================================================
 */


/*
 * Every connected client gets its own thread.
 *
 *
 * Example:
 *
 *
 * main thread
 *     |
 *     +---- client 1 -> handle_client()
 *     |
 *     +---- client 2 -> handle_client()
 *     |
 *     +---- client 3 -> handle_client()
 */
void handle_client(
    int client_fd
)
{
    /*
     * Display client connection.
     */
    std::cout
        << "[CLIENT] Connected: "
        << client_fd
        << "\n";


    /*
     * ================================================================
     * CLIENT LOOP
     * ================================================================
     *
     * We keep reading until the client disconnects.
     */
    while (true)
    {
        /*
         * Receive buffer.
         */
        char buffer[1024]{};


        /*
         * Wait for data from client.
         *
         * read() blocks until:
         *
         *     data arrives
         *
         * OR
         *
         *     client disconnects
         */
        ssize_t bytes =
            read(
                client_fd,
                buffer,
                sizeof(buffer) - 1
            );


        /*
         * ============================================================
         * CLIENT DISCONNECTED
         * ============================================================
         */
        if (bytes == 0)
        {
            std::cout
                << "[CLIENT] Disconnected: "
                << client_fd
                << "\n";

            /*
             * Remove this client from subscriptions.
             */
            remove_subscriber(
                client_fd
            );

            break;
        }


        /*
         * ============================================================
         * READ ERROR
         * ============================================================
         */
        if (bytes < 0)
        {
            perror("read");

            remove_subscriber(
                client_fd
            );

            break;
        }


        /*
         * ============================================================
         * CONVERT DATA TO STRING
         * ============================================================
         */

        buffer[bytes] = '\0';


        std::string command(
            buffer
        );


        /*
         * Display received command.
         */
        std::cout
            << "[COMMAND] "
            << command;


        /*
         * ============================================================
         * PUBLISH
         * ============================================================
         *
         * Format:
         *
         *     PUBLISH GPS_X 100
         */
        if (
            command.rfind(
                "PUBLISH ",
                0
            ) == 0
        )
        {
            /*
             * Remove "PUBLISH ".
             */
            std::string data =
                command.substr(8);


            /*
             * Find separator between topic and value.
             */
            auto space =
                data.find(' ');


            /*
             * Check that separator exists.
             */
            if (
                space !=
                std::string::npos
            )
            {
                /*
                 * Extract topic.
                 */
                std::string topic =
                    data.substr(
                        0,
                        space
                    );


                /*
                 * Extract value.
                 */
                std::string value =
                    data.substr(
                        space + 1
                    );


                /*
                 * Remove newline characters from value.
                 */
                value.erase(
                    value.find_last_not_of(
                        " \n\r\t"
                    ) + 1
                );


                /*
                 * Publish the message.
                 */
                publish_message(
                    topic,
                    value
                );
            }
        }


        /*
         * ============================================================
         * GET
         * ============================================================
         *
         * Format:
         *
         *     GET GPS_X
         */
        else if (
            command.rfind(
                "GET ",
                0
            ) == 0
        )
        {
            /*
             * Extract topic.
             */
            std::string topic =
                command.substr(4);


            /*
             * Remove whitespace.
             */
            topic.erase(
                topic.find_last_not_of(
                    " \n\r\t"
                ) + 1
            );


            /*
             * Lock database.
             */
            std::lock_guard<std::mutex> lock(
                database_mutex
            );


            /*
             * Search for topic.
             */
            auto it =
                database.find(topic);


            /*
             * Topic exists.
             */
            if (
                it != database.end()
            )
            {
                /*
                 * Create response.
                 */
                std::string response =
                    topic
                    + " = "
                    + it->second.value
                    + "\n";


                /*
                 * Send response.
                 */
                write(
                    client_fd,
                    response.c_str(),
                    response.size()
                );
            }


            /*
             * Topic does not exist.
             */
            else
            {
                std::string response =
                    "NOT_FOUND\n";


                write(
                    client_fd,
                    response.c_str(),
                    response.size()
                );
            }
        }


        /*
         * ============================================================
         * SUBSCRIBE
         * ============================================================
         *
         * Format:
         *
         *     SUBSCRIBE GPS_X
         */
        else if (
            command.rfind(
                "SUBSCRIBE ",
                0
            ) == 0
        )
        {
            /*
             * Extract topic.
             */
            std::string topic =
                command.substr(10);


            /*
             * Remove whitespace.
             */
            topic.erase(
                topic.find_last_not_of(
                    " \n\r\t"
                ) + 1
            );


            /*
             * Add subscriber to registry.
             */
            {
                std::lock_guard<std::mutex> lock(
                    subscribers_mutex
                );


                subscribers[topic].push_back(
                    Subscriber{
                        client_fd
                    }
                );
            }


            /*
             * Display subscription.
             */
            std::cout
                << "[SUBSCRIBE] Client "
                << client_fd
                << " -> "
                << topic
                << "\n";


            /*
             * Send confirmation.
             */
            std::string response =
                "SUBSCRIBED "
                + topic
                + "\n";


            write(
                client_fd,
                response.c_str(),
                response.size()
            );
        }


        /*
         * ============================================================
         * HEALTH
         * ============================================================
         *
         * Format:
         *
         *     HEALTH
         */
        else if (
            command.rfind(
                "HEALTH",
                0
            ) == 0
        )
        {
            std::string response =
                "OK\n";


            write(
                client_fd,
                response.c_str(),
                response.size()
            );
        }


        /*
         * ============================================================
         * UNKNOWN COMMAND
         * ============================================================
         */
        else
        {
            std::string response =
                "UNKNOWN_COMMAND\n";


            write(
                client_fd,
                response.c_str(),
                response.size()
            );
        }
    }


    /*
     * ================================================================
     * CLOSE CLIENT SOCKET
     * ================================================================
     */

    close(client_fd);


    std::cout
        << "[CLIENT] Thread finished: "
        << client_fd
        << "\n";
}


/*
 * ============================================================================
 * 11. MAIN
 * ============================================================================
 */

int main()
{
    /*
     * ================================================================
     * CREATE SERVER SOCKET
     * ================================================================
     */

    int server_fd =
        socket(
            AF_UNIX,
            SOCK_STREAM,
            0
        );


    if (server_fd < 0)
    {
        perror("socket");
        return 1;
    }


    /*
     * Remove old socket file.
     */
    unlink(
        SOCKET_PATH
    );


    /*
     * ================================================================
     * CREATE ADDRESS
     * ================================================================
     */

    sockaddr_un address{};


    address.sun_family =
        AF_UNIX;


    std::strncpy(
        address.sun_path,
        SOCKET_PATH,
        sizeof(address.sun_path) - 1
    );


    /*
     * ================================================================
     * BIND
     * ================================================================
     */

    if (
        bind(
            server_fd,
            reinterpret_cast<sockaddr *>(&address),
            sizeof(address)
        ) < 0
    )
    {
        perror("bind");

        close(server_fd);

        return 1;
    }


    /*
     * ================================================================
     * LISTEN
     * ================================================================
     */

    if (
        listen(
            server_fd,
            20
        ) < 0
    )
    {
        perror("listen");

        close(server_fd);

        return 1;
    }


    /*
     * ================================================================
     * SERVER STARTED
     * ================================================================
     */

    std::cout
        << "====================================\n";

    std::cout
        << "       MY_MOOSDB VERSION 2          \n";

    std::cout
        << "====================================\n";

    std::cout
        << "Socket: "
        << SOCKET_PATH
        << "\n";


    /*
     * ================================================================
     * MAIN SERVER LOOP
     * ================================================================
     */

    while (true)
    {
        /*
         * Wait for a new client.
         */
        int client_fd =
            accept(
                server_fd,
                nullptr,
                nullptr
            );


        /*
         * Check accept result.
         */
        if (
            client_fd < 0
        )
        {
            perror("accept");
            continue;
        }


        /*
         * ============================================================
         * CREATE CLIENT THREAD
         * ============================================================
         *
         * The important change from Version 1:
         *
         *
         * Version 1:
         *
         *     accept()
         *        ↓
         *     process
         *        ↓
         *     close
         *
         *
         * Version 2:
         *
         *     accept()
         *        ↓
         *     create thread
         *        ↓
         *     handle_client()
         *
         */

        std::thread(
            handle_client,
            client_fd
        ).detach();
    }


    /*
     * Cleanup.
     *
     * Currently unreachable because the server loop
     * is infinite.
     */
    close(server_fd);

    unlink(
        SOCKET_PATH
    );


    return 0;
}