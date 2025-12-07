//
//   Weather update client in C++
//   Connects SUB socket to tcp://localhost:5556
//   Collects weather updates and finds avg temp in zipcode
//

#include <zmq.hpp>
#include <iostream>
#include <string>
#include <sstream>

int main(int argc, char *argv[]) {
    zmq::context_t context(1);
    zmq::socket_t subscriber(context, zmq::socket_type::sub);

    std::cout << "Collecting updates from weather server..." << std::endl;
    subscriber.connect("tcp://localhost:5556");

    //  Subscribe to zipcode, default is NYC 10001
    const char *filter = (argc > 1) ? argv[1] : "10001";
    subscriber.set(zmq::sockopt::subscribe, filter);

    //  Process 20 updates
    int total_temp = 0;
    int update_nbr;
    for (update_nbr = 0; update_nbr < 20; update_nbr++) {
        zmq::message_t update;
        subscriber.recv(update, zmq::recv_flags::none);

        std::string update_str = update.to_string();
        std::stringstream ss(update_str);
        std::string zipcode, temperature, relhumidity;
        ss >> zipcode >> temperature >> relhumidity;

        total_temp += std::stoi(temperature);
        std::cout << "Receive temperature for zipcode '" << filter
                  << "' was " << temperature << " F" << std::endl;
    }

    std::cout << "Average temperature for zipcode '" << filter
              << "' was " << (double)total_temp / update_nbr << " F" << std::endl;

    return 0;
}
