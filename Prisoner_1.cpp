#include <iostream>
#include <winsock2.h>
#include <ws2tcpip.h>
#include <string>
#include <thread>
#include <mutex>
#include <regex>

#pragma comment(lib, "Ws2_32.lib")

#define SERVER_IP "127.0.0.1"
#define SERVER_PORT 54000
#define BUFFER_SIZE 1024

std::mutex mtx;
std::string last_response;
bool server_active = true;

int low =-1 , high=-1; // Initial guessing range
bool need_to_guess = true;

void receive_messages(SOCKET serverSocket) {
    char buf[BUFFER_SIZE];
    while (server_active) {
        ZeroMemory(buf, BUFFER_SIZE);
        int bytesReceived = recv(serverSocket, buf, BUFFER_SIZE, 0);
        if (bytesReceived <= 0) {
            std::cout << "Disconnected from server or escaped!\n";
            server_active = false;
            closesocket(serverSocket);
            exit(0);
        }
        std::string message(buf, bytesReceived);
        {
            std::lock_guard<std::mutex> lock(mtx);
            last_response = message;
            need_to_guess = true;
        }
        std::cout << "in receive_messages" << message;
    }
}

void parse_range_from_message(const std::string& message) {
    // Look for two numbers in the welcome message
    std::regex number_regex("(\\d+)");
    std::smatch matches;
    std::vector<long long> numbers;
    std::cout << "Welcome Message: [" << message << "]\n";
    auto begin = std::sregex_iterator(message.begin(), message.end(), number_regex);
    auto end = std::sregex_iterator();

    for (auto i = begin; i != end; ++i) {
        matches = *i;
        numbers.push_back(std::stoll(matches.str()));
    }
    std::cout << "Numbers size: [" << numbers.size() << "]\n";

    if (numbers.size() >= 3) {
        low = numbers[1];
        high = numbers[2];
        std::cout << "Detected range: [" << low << ", " << high << "]\n";
    }
}

int main() {
    WSADATA wsaData;
    WSAStartup(MAKEWORD(2,2), &wsaData);

    SOCKET serverSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);

    sockaddr_in hint;
    hint.sin_family = AF_INET;
    hint.sin_port = htons(SERVER_PORT);
    inet_pton(AF_INET, SERVER_IP, &hint.sin_addr);

    int connResult = connect(serverSocket, (sockaddr*)&hint, sizeof(hint));
    if (connResult == SOCKET_ERROR) {
        std::cerr << "Failed to connect to server.\n";
        closesocket(serverSocket);
        WSACleanup();
        return 1;
    }

    std::cout << "Connected to the prison server!\n";

    // Start receiving messages
    std::thread receiver(receive_messages, serverSocket);
    std::cout << "received first message!\n" << last_response ;

      // Wait for welcome message that contains range
      while ((low == -1 || high == -1) && server_active) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        std::lock_guard<std::mutex> lock(mtx);
        if (last_response.find("Welcome") != std::string::npos) {
            parse_range_from_message(last_response);
            need_to_guess = true;
        }
    }
    int mid=-1;
    while (server_active) {
        {
            std::lock_guard<std::mutex> lock(mtx);
            if (!need_to_guess) continue;
           
            // Adjust range based on server feedback
            if (last_response.find("too low") != std::string::npos) {
                low = mid+1;
            } else if (last_response.find("too high") != std::string::npos) {
                high = mid-1;
            } else if (last_response.find("Correct") != std::string::npos) {
                server_active = false;
                break;
            }
            
            if (low > high) {
                std::cerr << "Error: No valid guesses left.\n";
                server_active = false;
                break;
            }
            std::cout << "low:--  " << low <<"\n" ; 
              std::cout << "high:--  " << high <<"\n" ; 
            std::srand(static_cast<unsigned int>(std::time(nullptr))); 
             mid=std::rand()%(high-low+1)+low;
            std::string guess = std::to_string(mid);
            std::cout << "guess:--  " << guess <<"\n" ;  
            int sendResult = send(serverSocket, guess.c_str(), guess.size(), 0);
            if (sendResult == SOCKET_ERROR) {
                std::cerr << "Failed to send guess.\n";
                server_active = false;
                break;
            }

            need_to_guess = false; // Wait for server response
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(200));
    }

    receiver.join();

    closesocket(serverSocket);
    WSACleanup();
    return 0;
}