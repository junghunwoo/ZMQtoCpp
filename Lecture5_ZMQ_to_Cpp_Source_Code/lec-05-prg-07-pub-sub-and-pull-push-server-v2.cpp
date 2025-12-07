//
//   Message forwarder v2 in C++
//   Connects PULL socket to tcp://*:5558
//   Connects PUB socket to tcp://*:5557
//   Forwards messages from PULL to PUB
//

#include <zmq.hpp>
#include <iostream>

int main() {
    zmq::context_t context(1);

    //  Socket to receive messages on
    zmq::socket_t receiver(context, zmq::socket_type::pull);
    receiver.bind("tcp://*:5558");

    //  Socket to send messages to
    zmq::socket_t publisher(context, zmq::socket_type::pub);
    publisher.bind("tcp://*:5557");

    std::cout << "Message forwarder v2 is running..." << std::endl;

    while (true) {
        zmq::message_t message;
        receiver.recv(message, zmq::recv_flags::none);

        std::cout << "server: publishing update => " << message.to_string() << std::endl;

        publisher.send(message, zmq::send_flags::none);
    }

    return 0;
}
