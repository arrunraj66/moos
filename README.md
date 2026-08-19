# MY_MOOSDB

Educational middleware project inspired by the architecture and concepts of MOOS.

This project is being developed from the ground up to understand:

- Message databases
- Publish/Subscribe middleware
- IPC
- Unix Domain Sockets
- Client/server architecture
- Persistent connections
- Multithreading
- Message routing
- Subscription management
- Message queues
- Backpressure
- Robotics middleware architecture

## Current Status

### Version 1

- Unix Domain Socket
- PUBLISH
- GET
- Central message store

### Version 2

- Multiple clients
- Client threads
- SUBSCRIBE
- Persistent subscriber connections
- Automatic message forwarding

### Version 3 - Planned

- Message router
- Per-subscriber queues
- Producer/consumer architecture
- Backpressure

## Current Architecture

```text
                    MY_MOOSDB
                        |
             +----------+----------+
             |          |          |
             v          v          v
         Publisher  Subscriber   Reader
             |          |          |
             +----------+----------+
                        |
                Message Store
                        |
                Subscription
                   Registry
