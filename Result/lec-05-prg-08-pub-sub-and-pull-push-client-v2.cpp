//
//   Client for the message forwarder v2 in C++
//   Subscribes to PUB socket at tcp://localhost:5557
//   Pushes status messages to PULL socket at tcp://localhost:5558
//

#include <zmq.hpp>
#include <iostream>
#include <string>
#include <random>
#include <chrono>
#include <thread>
#include <vector>

int main(int argc, char *argv[]) {
    if (argc < 2) {
        std::cerr << "Usage: " << argv[0] << " <clientID>" << std::endl;
        return 1;
    }
    std::string clientID = argv[1];

    zmq::context_t context(1);

    // Socket to receive messages on
    zmq::socket_t subscriber(context, zmq::socket_type::sub);
    subscriber.set(zmq::sockopt::subscribe, "");
    subscriber.connect("tcp://localhost:5557");

    // Socket to send messages to
    zmq::socket_t publisher(context, zmq::socket_type::push);
    publisher.connect("tcp://localhost:5558");

    // Initialize random number generator
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<> dist(1, 100);

    std::cout << "Client " << clientID << " is running..." << std::endl;

    while (true) {
        std::vector<zmq::pollitem_t> items = {
            { static_cast<void*>(subscriber), 0, ZMQ_POLLIN, 0 }
        };

        zmq::poll(items, std::chrono::milliseconds(100));

        if (items[0].revents & ZMQ_POLLIN) {
            zmq::message_t message;
            subscriber.recv(message, zmq::recv_flags::none);
            std::cout << clientID << ": receive status => " << message.to_string() << std::endl;
        } else {
            int rand_val = dist(gen);
            if (rand_val < 10) {
                std::this_thread::sleep_for(std::chrono::seconds(1));
                std::string msg = "(" + clientID + ":ON)";
                publisher.send(zmq::buffer(msg), zmq::send_flags::none);
                std::cout << clientID << ": send status - activated" << std::endl;
            } else if (rand_val > 90) {
                std::this_thread::sleep_for(std::chrono::seconds(1));
                std::string msg = "(" + clientID + ":OFF)";
                publisher.send(zmq::buffer(msg), zmq::send_flags::none);
                std::cout << clientID << ": send status - deactivated" << std::endl;
            }
        }
    }

    return 0;
}
