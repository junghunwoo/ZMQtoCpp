//
//   Asynchronous Client in C++ (Multi-Threaded, Thread-Safe)
//   Connects two DEALER sockets (sender/receiver) to tcp://localhost:5570
//   One thread sends requests, another receives replies, each with its own socket.
//

#include <zmq.hpp>
#include <iostream>
#include <string>
#include <vector>
#include <thread>
#include <chrono>

// Receiver thread function
void ReceiverThread(zmq::context_t& context, const std::string& identity) {
    // Create its own DEALER socket for receiving
    zmq::socket_t receiver(context, zmq::socket_type::dealer);
    receiver.set(zmq::sockopt::routing_id, identity);
    receiver.connect("tcp://localhost:5570");

    std::cout << "Receiver thread started for client " << identity << std::endl;

    while (true) {
        try {
            zmq::message_t reply;
            // Blocking recv
            receiver.recv(reply, zmq::recv_flags::none);
            std::cout << identity << " received: " << reply.to_string() << std::endl;
        }
        catch (const zmq::error_t& e) {
            if (e.num() == ETERM) break; // Context terminated
            std::cerr << "Receiver thread exception: " << e.what() << std::endl;
        }
    }
}

// Sender thread function
void SenderThread(zmq::context_t& context, const std::string& identity) {
    // Create its own DEALER socket for sending
    zmq::socket_t sender(context, zmq::socket_type::dealer);
    sender.set(zmq::sockopt::routing_id, identity);
    sender.connect("tcp://localhost:5570");

    std::cout << "Sender thread started for client " << identity << std::endl;
    
    int reqs = 0;
    while (true) {
        try {
            reqs++;
            std::cout << "Req #" << reqs << " sent.." << std::endl;
            std::string request_str = "request #" + std::to_string(reqs);
            sender.send(zmq::buffer(request_str), zmq::send_flags::none);
            std::this_thread::sleep_for(std::chrono::seconds(1));
        }
        catch (const zmq::error_t& e) {
            if (e.num() == ETERM) break; // Context terminated
            std::cerr << "Sender thread exception: " << e.what() << std::endl;
        }
    }
}

int main(int argc, char *argv[]) {
    if (argc < 2) {
        std::cerr << "Usage: " << argv[0] << " <client_id>" << std::endl;
        return 1;
    }
    std::string identity = argv[1];

    // Create a context for the entire application.
    // ZeroMQ recommends one context per application.
    // The number of IO threads can be set here, but 1 is usually sufficient for client.
    zmq::context_t context(1);

    std::cout << "Client " << identity << " main thread started" << std::endl;

    // Launch sender and receiver threads, passing the context by reference
    // Each thread gets its own socket from this shared context.
    std::thread sender_thread(SenderThread, std::ref(context), identity);
    std::thread receiver_thread(ReceiverThread, std::ref(context), identity);

    // Main thread waits for sender and receiver threads to finish.
    // In this example, they run indefinitely, so these joins would
    // typically only be reached upon context termination or explicit thread shutdown.
    sender_thread.join();
    receiver_thread.join();

    // Context will be terminated when it goes out of scope,
    // which will also terminate any associated threads/sockets.
    return 0;
}
