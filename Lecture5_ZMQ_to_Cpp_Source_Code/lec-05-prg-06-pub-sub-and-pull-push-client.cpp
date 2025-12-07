//
//   Client for the message forwarder in C++
//   Subscribes to PUB socket at tcp://localhost:5557
//   Pushes to PULL socket at tcp://localhost:5558
//

#include <zmq.hpp>
#include <iostream>
#include <string>
#include <random>
#include <chrono>
#include <vector>

int main() {
    zmq::context_t context(1);

    //  Socket to receive messages on
    zmq::socket_t subscriber(context, zmq::socket_type::sub);
    subscriber.set(zmq::sockopt::subscribe, "");
    subscriber.connect("tcp://localhost:5557");

    //  Socket to send messages to
    zmq::socket_t publisher(context, zmq::socket_type::push);
    publisher.connect("tcp://localhost:5558");

    // Initialize random number generator
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<> dist(1, 100);
    
    std::cout << "Client is running..." << std::endl;

    while (true) {
        // Poll for incoming messages on the subscriber socket
        std::vector<zmq::pollitem_t> items = {
            { static_cast<void*>(subscriber), 0, ZMQ_POLLIN, 0 }
        };

        // Poll with a 100ms timeout
        zmq::poll(items, std::chrono::milliseconds(100));

        if (items[0].revents & ZMQ_POLLIN) {
            zmq::message_t message;
            subscriber.recv(message, zmq::recv_flags::none);
            std::cout << "I: received message " << message.to_string() << std::endl;
        } else {
            int rand_val = dist(gen);
            if (rand_val < 10) {
                std::string msg_str = std::to_string(rand_val);
                publisher.send(zmq::buffer(msg_str), zmq::send_flags::none);
                std::cout << "I: sending message " << rand_val << std::endl;
            }
        }
    }

    return 0;
}
