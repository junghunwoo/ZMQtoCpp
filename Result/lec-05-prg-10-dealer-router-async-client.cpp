//
//   Asynchronous Client in C++
//   Connects a DEALER socket to tcp://localhost:5570
//   Sends a request every second, and waits for a reply.
//

#include <zmq.hpp>
#include <iostream>
#include <string>
#include <vector>
#include <thread>
#include <chrono>

int main(int argc, char *argv[]) {
    if (argc < 2) {
        std::cerr << "Usage: " << argv[0] << " <client_id>" << std::endl;
        return 1;
    }
    std::string identity = argv[1];

    zmq::context_t context(1);
    zmq::socket_t socket(context, zmq::socket_type::dealer);

    // Set the client's identity
    socket.set(zmq::sockopt::routing_id, identity);
    socket.connect("tcp://localhost:5570");

    std::cout << "Client " << identity << " started" << std::endl;

    std::vector<zmq::pollitem_t> poll_items = {
        { static_cast<void*>(socket), 0, ZMQ_POLLIN, 0 }
    };

    int reqs = 0;
    while (true) {
        reqs++;
        std::cout << "Req #" << reqs << " sent.." << std::endl;
        std::string request_str = "request #" + std::to_string(reqs);
        socket.send(zmq::buffer(request_str), zmq::send_flags::none);

        std::this_thread::sleep_for(std::chrono::seconds(1));

        // Poll for a reply with a 1-second timeout
        zmq::poll(poll_items, std::chrono::milliseconds(1000));

        if (poll_items[0].revents & ZMQ_POLLIN) {
            zmq::message_t reply;
            socket.recv(reply, zmq::recv_flags::none);
            std::cout << identity << " received: " << reply.to_string() << std::endl;
        }
    }

    return 0;
}
