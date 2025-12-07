//
//   Asynchronous Server in C++
//   Uses a ROUTER-DEALER broker to connect clients to workers.
//

#include <zmq.hpp>
#include <iostream>
#include <string>
#include <vector>
#include <thread>
#include <memory>

//  ServerWorker function
//  This is the worker thread that processes requests.
void ServerWorker(zmq::context_t& context, int id) {
    // Create a DEALER socket to connect to the backend
    zmq::socket_t worker(context, zmq::socket_type::dealer);
    worker.connect("inproc://backend");

    std::cout << "Worker#" << id << " started" << std::endl;

    try {
        while (true) {
            // Wait for a multipart message (identity, message)
            zmq::message_t identity;
            worker.recv(identity, zmq::recv_flags::none);

            zmq::message_t message;
            worker.recv(message, zmq::recv_flags::none);

            std::cout << "Worker#" << id << " received " << message.to_string()
                      << " from " << identity.to_string() << std::endl;
            
            // Do some "work"
            std::this_thread::sleep_for(std::chrono::seconds(1));

            // Echo the message back to the client
            worker.send(identity, zmq::send_flags::sndmore);
            worker.send(message, zmq::send_flags::none);
        }
    }
    catch (const std::exception& e) {
        std::cerr << "Worker#" << id << " exception: " << e.what() << std::endl;
    }
}

// Main server task
int main(int argc, char *argv[]) {
    if (argc < 2) {
        std::cerr << "Usage: " << argv[0] << " <num_workers>" << std::endl;
        return 1;
    }
    int num_workers = std::stoi(argv[1]);

    zmq::context_t context(1);

    // Frontend socket to talk to clients
    zmq::socket_t frontend(context, zmq::socket_type::router);
    frontend.bind("tcp://*:5570");

    // Backend socket to talk to workers
    zmq::socket_t backend(context, zmq::socket_type::dealer);
    backend.bind("inproc://backend");

    // Launch worker threads
    std::vector<std::thread> workers;
    for (int i = 0; i < num_workers; ++i) {
        workers.emplace_back(ServerWorker, std::ref(context), i);
    }

    std::cout << "Server started with " << num_workers << " workers." << std::endl;

    // Start the proxy
    try {
        zmq::proxy(frontend, backend);
    }
    catch (const std::exception& e) {
        std::cerr << "Proxy exception: " << e.what() << std::endl;
    }

    // Join worker threads
    for (auto& worker : workers) {
        if (worker.joinable()) {
            worker.join();
        }
    }

    return 0;
}
