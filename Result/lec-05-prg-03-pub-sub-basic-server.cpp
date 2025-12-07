//
//   Weather update server in C++
//   Binds PUB socket to tcp://*:5556
//   Publishes random weather updates
//

#include <zmq.hpp>
#include <iostream>
#include <string>
#include <random>
#include <thread>
#include <chrono>

int main() {
    zmq::context_t context(1);
    zmq::socket_t publisher(context, zmq::socket_type::pub);
    publisher.bind("tcp://*:5556");

    std::cout << "Publishing updates at weather server..." << std::endl;

    //  Initialize random number generator
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<> zipcode_dist(1, 99999);
    std::uniform_int_distribution<> temp_dist(-80, 135);
    std::uniform_int_distribution<> relhumidity_dist(10, 60);

    while (true) {
        int zipcode = zipcode_dist(gen);
        int temperature = temp_dist(gen);
        int relhumidity = relhumidity_dist(gen);

        std::string update = std::to_string(zipcode) + " " + std::to_string(temperature) + " " + std::to_string(relhumidity);

        publisher.send(zmq::buffer(update), zmq::send_flags::none);

        // To avoid flooding, let's add a small delay
    }

    return 0;
}
