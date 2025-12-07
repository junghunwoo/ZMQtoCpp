//
//   P2P Decentralized Chat in C++
//   A C++ translation of the Python P2P DeChat example.
//   This application discovers a peer server on the local network.
//   If no server is found, it becomes the server.
//   It then handles user registration and relays chat messages.
//

#include <zmq.hpp>
#include <iostream>
#include <string>
#include <vector>
#include <thread>
#include <chrono>
#include <random>
#include <sstream>
#include <atomic>
#include <utility> // For std::pair

// Windows-specific includes for IP address retrieval
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "ws2_32.lib")
#endif

// Global flag to signal threads to shut down
std::atomic<bool> global_flag_shutdown{false};

// =====================================================================
// UTILITY FUNCTION
// =====================================================================

// Try to determine the local IP address of the machine (Windows specific)
std::string get_local_ip_cpp() {
#ifdef _WIN32
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        return "127.0.0.1";
    }

    char host_name[256];
    if (gethostname(host_name, sizeof(host_name)) == SOCKET_ERROR) {
        WSACleanup();
        return "127.0.0.1";
    }

    struct hostent *host_entry = gethostbyname(host_name);
    if (host_entry == nullptr) {
        WSACleanup();
        return "127.0.0.1";
    }

    for (int i = 0; host_entry->h_addr_list[i] != 0; ++i) {
        struct in_addr addr;
        memcpy(&addr, host_entry->h_addr_list[i], sizeof(struct in_addr));
        char* ip_addr_str = inet_ntoa(addr);
        // A simple heuristic to prefer non-localhost addresses
        if (std::string(ip_addr_str) != "127.0.0.1") {
            WSACleanup();
            return ip_addr_str;
        }
    }
    
    WSACleanup();
    return "127.0.0.1";
#else
    // Placeholder for other OS
    return "127.0.0.1";
#endif
}

// =====================================================================
// NAME SERVER DISCOVERY
// =====================================================================

// Search for P2P name server in the local network.
std::string search_nameserver(zmq::context_t& context, const std::string& ip_mask, int port_nameserver) {
    zmq::socket_t req(context, zmq::socket_type::sub);
    req.set(zmq::sockopt::rcvtimeo, 2000); // 2-second timeout
    req.set(zmq::sockopt::subscribe, "NAMESERVER");

    for (int last = 1; last < 255; ++last) {
        std::string target_ip_addr = "tcp://" + ip_mask + "." + std::to_string(last) + ":" + std::to_string(port_nameserver);
        req.connect(target_ip_addr);
    }
    
    try {
        zmq::message_t res;
        auto result = req.recv(res);
        if (result.has_value()) {
            std::string res_str = res.to_string();
            size_t pos = res_str.find(':');
            if (pos != std::string::npos) {
                return res_str.substr(pos + 1);
            }
        }
    }
    catch (const zmq::error_t&) {
        // Expected to fail if no server is found
    }
    return ""; // Return empty string if not found
}

// =====================================================================
// SERVER-MODE THREADS
// =====================================================================

// Generate periodic (1 second) beacon message.
void BeaconNameserverThread(zmq::context_t& context, const std::string& local_ip_addr, int port_nameserver) {
    zmq::socket_t socket(context, zmq::socket_type::pub);
    socket.bind("tcp://" + local_ip_addr + ":" + std::to_string(port_nameserver));
    std::cout << "Local P2P name server beacon bind to tcp://" << local_ip_addr << ":" << port_nameserver << "." << std::endl;
    
    std::string msg = "NAMESERVER:" + local_ip_addr;
    while (!global_flag_shutdown) {
        try {
            std::this_thread::sleep_for(std::chrono::seconds(1));
            socket.send(zmq::buffer(msg), zmq::send_flags::none);
        }
        catch (const zmq::error_t& e) {
            if (e.num() == ETERM) break;
        }
    }
}

// User subscription manager {ip address and user id}.
void UserManagerNameserverThread(zmq::context_t& context, const std::string& local_ip_addr, int port_subscribe) {
    std::vector<std::pair<std::string, std::string>> user_db;
    zmq::socket_t socket(context, zmq::socket_type::rep);
    socket.bind("tcp://" + local_ip_addr + ":" + std::to_string(port_subscribe));
    std::cout << "Local P2P DB server activated at tcp://" << local_ip_addr << ":" << port_subscribe << "." << std::endl;

    while (!global_flag_shutdown) {
        try {
            zmq::message_t user_req_msg;
            // Poll to allow for clean shutdown
            if (socket.recv(user_req_msg, zmq::recv_flags::dontwait)) {
                std::string user_req_str = user_req_msg.to_string();
                size_t pos = user_req_str.find(':');
                if (pos != std::string::npos) {
                    std::string ip = user_req_str.substr(0, pos);
                    std::string name = user_req_str.substr(pos + 1);
                    user_db.emplace_back(ip, name);
                    std::cout << "User registration '" << name << "' from '" << ip << "'." << std::endl;
                    socket.send(zmq::buffer("ok"), zmq::send_flags::none);
                }
            } else {
                 std::this_thread::sleep_for(std::chrono::milliseconds(100));
            }
        }
        catch (const zmq::error_t& e) {
            if (e.num() == ETERM) break;
        }
    }
}

// Relay message between p2p users.
void RelayServerNameserverThread(zmq::context_t& context, const std::string& local_ip_addr, int port_chat_publisher, int port_chat_collector) {
    zmq::socket_t publisher(context, zmq::socket_type::pub);
    publisher.bind("tcp://" + local_ip_addr + ":" + std::to_string(port_chat_publisher));
    zmq::socket_t collector(context, zmq::socket_type::pull);
    collector.bind("tcp://" + local_ip_addr + ":" + std::to_string(port_chat_collector));
    std::cout << "Local P2P relay server activated at tcp://" << local_ip_addr << ":" << port_chat_publisher << " & " << port_chat_collector << "." << std::endl;

    while (!global_flag_shutdown) {
        try {
            zmq::message_t message;
            if(collector.recv(message, zmq::recv_flags::dontwait)) {
                std::string msg_str = message.to_string();
                std::cout << "p2p-relay:<==> " << msg_str << std::endl;
                std::string relay_msg = "RELAY:" + msg_str;
                publisher.send(zmq::buffer(relay_msg), zmq::send_flags::none);
            } else {
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
            }
        }
        catch (const zmq::error_t& e) {
            if (e.num() == ETERM) break;
        }
    }
}

// =====================================================================
// CHAT CLIENT THREAD
// =====================================================================

void ChatClientThread(zmq::context_t& context, const std::string& server_ip, const std::string& user_name, const std::string& local_ip, int pub_port, int coll_port) {
    zmq::socket_t p2p_rx(context, zmq::socket_type::sub);
    p2p_rx.set(zmq::sockopt::subscribe, "RELAY");
    p2p_rx.connect("tcp://" + server_ip + ":" + std::to_string(pub_port));
    
    zmq::socket_t p2p_tx(context, zmq::socket_type::push);
    p2p_tx.connect("tcp://" + server_ip + ":" + std::to_string(coll_port));
    
    std::cout << "Starting autonomous message transmit and receive scenario." << std::endl;

    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<> dist(1, 100);

    while (!global_flag_shutdown) {
        try {
            zmq::message_t message;
            if (p2p_rx.recv(message, zmq::recv_flags::dontwait)) {
                std::string msg_str = message.to_string();
                size_t first_colon = msg_str.find(':');
                if (first_colon != std::string::npos) {
                    size_t second_colon = msg_str.find(':', first_colon + 1);
                    if (second_colon != std::string::npos) {
                         std::cout << "p2p-recv::<<== " << msg_str.substr(first_colon + 1) << std::endl;
                    }
                }
            } else {
                int rand = dist(gen);
                if (rand < 10) {
                    std::this_thread::sleep_for(std::chrono::seconds(3));
                    std::string msg = "(" + user_name + "," + local_ip + ":ON)";
                    p2p_tx.send(zmq::buffer(msg), zmq::send_flags::none);
                    std::cout << "p2p-send::==>> " << msg << std::endl;
                } else if (rand > 90) {
                    std::this_thread::sleep_for(std::chrono::seconds(3));
                    std::string msg = "(" + user_name + "," + local_ip + ":OFF)";
                    p2p_tx.send(zmq::buffer(msg), zmq::send_flags::none);
                    std::cout << "p2p-send::==>> " << msg << std::endl;
                }
            }
             std::this_thread::sleep_for(std::chrono::milliseconds(100));
        } catch (const zmq::error_t& e) {
            if (e.num() == ETERM) break;
        }
    }
}

// =====================================================================
// MAIN FUNCTION
// =====================================================================

int main(int argc, char *argv[]) {
    if (argc < 2) {
        std::cerr << "Usage: " << argv[0] << " <user_name>" << std::endl;
        return 1;
    }
    std::cout << "Starting p2p chatting program." << std::endl;
    
    std::string user_name = argv[1];
    std::string local_ip = get_local_ip_cpp();
    std::string ip_mask = local_ip.substr(0, local_ip.rfind('.'));

    int port_nameserver = 9001;
    int port_chat_publisher = 9002;
    int port_chat_collector = 9003;
    int port_subscribe = 9004;

    zmq::context_t context(4); // Context with a few IO threads

    std::cout << "Searching for p2p server." << std::endl;
    std::string name_server_ip_addr = search_nameserver(context, ip_mask, port_nameserver);

    std::string ip_addr_p2p_server;
    std::vector<std::thread> server_threads;

    if (name_server_ip_addr.empty()) {
        ip_addr_p2p_server = local_ip;
        std::cout << "P2P server is not found, and p2p server mode is activated." << std::endl;
        
        server_threads.emplace_back(BeaconNameserverThread, std::ref(context), local_ip, port_nameserver);
        std::cout << "P2P beacon server is activated." << std::endl;

        server_threads.emplace_back(UserManagerNameserverThread, std::ref(context), local_ip, port_subscribe);
        std::cout << "P2P subscriber database server is activated." << std::endl;

        server_threads.emplace_back(RelayServerNameserverThread, std::ref(context), local_ip, port_chat_publisher, port_chat_collector);
        std::cout << "P2P message relay server is activated." << std::endl;
    } else {
        ip_addr_p2p_server = name_server_ip_addr;
        std::cout << "P2P server found at " << ip_addr_p2p_server << ", and p2p client mode is activated." << std::endl;
    }

    std::cout << "Starting user registration procedure." << std::endl;
    try {
        zmq::socket_t db_client_socket(context, zmq::socket_type::req);
        db_client_socket.connect("tcp://" + ip_addr_p2p_server + ":" + std::to_string(port_subscribe));
        
        std::string reg_msg = local_ip + ":" + user_name;
        db_client_socket.send(zmq::buffer(reg_msg), zmq::send_flags::none);

        zmq::message_t reply;
        if (db_client_socket.recv(reply) && reply.to_string() == "ok") {
            std::cout << "User registration to p2p server completed." << std::endl;
        } else {
            std::cout << "User registration to p2p server failed." << std::endl;
        }
    } catch (const std::exception& e) {
        std::cerr << "Registration exception: " << e.what() << std::endl;
    }

    std::cout << "Starting message transfer procedure." << std::endl;
    std::thread chat_thread(ChatClientThread, std::ref(context), ip_addr_p2p_server, user_name, local_ip, port_chat_publisher, port_chat_collector);
    
    std::cout << "Press Enter to quit." << std::endl;
    std::cin.get();
    
    std::cout << "Closing p2p chatting program." << std::endl;
    global_flag_shutdown = true;

    context.shutdown(); // Or context.close()

    for(auto& t : server_threads) {
        if(t.joinable()) t.join();
    }
    if(chat_thread.joinable()) chat_thread.join();

    return 0;
}
