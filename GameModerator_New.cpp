#include <iostream>
#include <winsock2.h>
#include <ws2tcpip.h>
#include <thread>
#include <mutex>
#include <vector>
#include <atomic>
#include <string>
#include <cstdlib>
#include <ctime>

#pragma comment(lib, "Ws2_32.lib")

#define SERVER_PORT 54000
#define BUFFER_SIZE 4096

std::mutex cout_mutex;
std::mutex escape_mutex;
std::atomic<int> connected_clients(0);
std::vector<std::string> escape_order;

// Global game variables
int L, R, X;

// Function to initialize the game
void initializeGame() {
    int min_diff = 10000;
    int max_diff = 100000;
    std::srand(static_cast<unsigned int>(std::time(nullptr)));
    L = std::rand() % 1000000 + 1; // L in [1, 10^6]
    int diff = std::rand() % (max_diff - min_diff + 1) + min_diff;
    R = L + diff;

    X = L + std::rand() % (R - L + 1); // X in [L, R]
}

void handle_client(SOCKET clientSocket, std::string prisoner_name) {
    {
        std::lock_guard<std::mutex> lock(cout_mutex);
        std::cout << "New prisoner connected: " << prisoner_name << std::endl;
    }

    // Send initial L and R
    std::string welcome_message = "Welcome " + prisoner_name + "! Guess the number between " + std::to_string(L) + " and " + std::to_string(R) + "\n";
    send(clientSocket, welcome_message.c_str(), welcome_message.size(), 0);

    char buf[BUFFER_SIZE];
    bool escaped = false;

    while (!escaped) {
        ZeroMemory(buf, BUFFER_SIZE);
        int bytesReceived = recv(clientSocket, buf, BUFFER_SIZE, 0);
        if (bytesReceived <= 0) {
            {
                std::lock_guard<std::mutex> lock(cout_mutex);
                std::cout << prisoner_name << " disconnected unexpectedly.\n";
            }
            closesocket(clientSocket);
            connected_clients--;
            return;
        }

        std::string guess_str(buf, bytesReceived);
        int guess = std::stoi(guess_str);

        std::string response;
        if (guess < X) {
            response = "Your guess is too low. Try again.\n";
        } else if (guess > X) {
            response = "Your guess is too high. Try again.\n";
        } else {
            response = "Correct! You have escaped the prison!\n";
            escaped = true;
        }

        send(clientSocket, response.c_str(), response.size(), 0);

        if (escaped) {
            {
                std::lock_guard<std::mutex> lock(cout_mutex);
                std::cout << prisoner_name << " has escaped!" << std::endl;
            }
            {
                std::lock_guard<std::mutex> lock(escape_mutex);
                escape_order.push_back(prisoner_name);
            }
            closesocket(clientSocket);
            connected_clients--;

            if (connected_clients == 0) {
                std::this_thread::sleep_for(std::chrono::seconds(1)); // Let last messages settle
                {
                    std::lock_guard<std::mutex> lock(cout_mutex);
                    std::cout << "\n==== Final Escape Order ====\n";
                    int rank = 1;
                    for (const auto& name : escape_order) {
                        std::cout << rank << ". " << name << std::endl;
                        rank++;
                    }
                    std::cout << "\nAll prisoners have escaped. Server shutting down!\n";
                }
                exit(0);
            }
        }
    }
}

int main() {
    WSADATA wsaData;
    WSAStartup(MAKEWORD(2,2), &wsaData);

    SOCKET listening = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listening == INVALID_SOCKET) {
        std::cerr << "Can't create a socket! Quitting.\n";
        WSACleanup();
        return 1;
    }

    sockaddr_in hint;
    hint.sin_family = AF_INET;
    hint.sin_port = htons(SERVER_PORT);
    hint.sin_addr.s_addr = INADDR_ANY;

    bind(listening, (sockaddr*)&hint, sizeof(hint));
    listen(listening, SOMAXCONN);

    std::cout << "Server is running and waiting for prisoners...\n";
    initializeGame();

    {
        std::lock_guard<std::mutex> lock(cout_mutex);
        std::cout << "Server started. Range [" << L << ", " << R << "], \n";
         std::cout << "secret number chosen.= " << X << std::endl;
    }

    int prisoner_count = 1;

    while (true) {
        sockaddr_in client;
        int clientSize = sizeof(client);

        SOCKET clientSocket = accept(listening, (sockaddr*)&client, &clientSize);
        if (clientSocket == INVALID_SOCKET) {
            std::cerr << "Problem with client connecting!\n";
            continue;
        }

        std::string prisoner_name = "Prisoner" + std::to_string(prisoner_count++);

        connected_clients++;

        std::thread t(handle_client, clientSocket, prisoner_name);
        t.detach();
    }

    closesocket(listening);
    WSACleanup();
    return 0;
}