#include <iostream>
#include <fstream>
#include <string>
#include <cstring>
#include <arpa/inet.h>
#include <unistd.h>
#include <openssl/aes.h>
#include <openssl/rand.h>
#include <filesystem>
#include <vector>

#define PORT 8050
#define BUFFER_SIZE 1024

const unsigned char AES_KEY_256[32] = "thisisaverysecureaeskey12345678"; // exactly 32 chars

namespace fs = std::filesystem;

void decryptFile(const std::string &infile, const std::string &outfile) {
    std::ifstream in(infile, std::ios::binary);
    std::ofstream out(outfile, std::ios::binary);

    unsigned char iv[AES_BLOCK_SIZE];
    in.read((char*)iv, AES_BLOCK_SIZE);

    AES_KEY decKey;
    AES_set_decrypt_key(AES_KEY_256, 256, &decKey);

    unsigned char inbuf[BUFFER_SIZE], outbuf[BUFFER_SIZE];
    int numRead = 0;

    while ((numRead = in.readsome((char*)inbuf, BUFFER_SIZE)) > 0) {
        AES_cbc_encrypt(inbuf, outbuf, numRead, &decKey, iv, AES_DECRYPT);
        out.write((char*)outbuf, numRead);
    }
}

void encryptFile(const std::string &infile, const std::string &outfile) {
    std::ifstream in(infile, std::ios::binary);
    std::ofstream out(outfile, std::ios::binary);

    unsigned char iv[AES_BLOCK_SIZE];
    RAND_bytes(iv, AES_BLOCK_SIZE);
    out.write((char*)iv, AES_BLOCK_SIZE);

    AES_KEY encKey;
    AES_set_encrypt_key(AES_KEY_256, 256, &encKey);

    unsigned char inbuf[BUFFER_SIZE], outbuf[BUFFER_SIZE];
    int numRead = 0;

    while ((numRead = in.readsome((char*)inbuf, BUFFER_SIZE)) > 0) {
        AES_cbc_encrypt(inbuf, outbuf, numRead, &encKey, iv, AES_ENCRYPT);
        out.write((char*)outbuf, numRead);
    }
}

int main() {
    int server_fd, new_socket;
    struct sockaddr_in address;
    int addrlen = sizeof(address);

    const std::string correct_user = "admin";
    const std::string correct_pass = "1234";

    if ((server_fd = socket(AF_INET, SOCK_STREAM, 0)) == 0) {
        perror("Socket failed");
        return 1;
    }

    int opt = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(PORT);

    if (bind(server_fd, (struct sockaddr*)&address, sizeof(address)) < 0) {
        perror("Bind failed");
        return 1;
    }

    if (listen(server_fd, 3) < 0) {
        perror("Listen failed");
        return 1;
    }

    std::cout << "[SERVER] Listening on port " << PORT << "...\n";

    if ((new_socket = accept(server_fd, (struct sockaddr*)&address, (socklen_t*)&addrlen)) < 0) {
        perror("Accept failed");
        return 1;
    }

    std::cout << "[SERVER] Client connected.\n";

    char buffer[BUFFER_SIZE] = {0};
    read(new_socket, buffer, BUFFER_SIZE);
    std::string username = buffer;
    memset(buffer, 0, BUFFER_SIZE);

    read(new_socket, buffer, BUFFER_SIZE);
    std::string password = buffer;
    memset(buffer, 0, BUFFER_SIZE);

    if (username == correct_user && password == correct_pass) {
        std::string ok = "OK";
        send(new_socket, ok.c_str(), ok.size(), 0);
        std::cout << "[SERVER] Auth successful for user: " << username << "\n";
    } else {
        std::string fail = "ERROR";
        send(new_socket, fail.c_str(), fail.size(), 0);
        std::cout << "[SERVER] Authentication failed.\n";
        close(new_socket);
        close(server_fd);
        return 0;
    }

    read(new_socket, buffer, BUFFER_SIZE);
    std::string command = buffer;
    memset(buffer, 0, BUFFER_SIZE);

    if (command == "UPLOAD") {
        long file_size;
        read(new_socket, &file_size, sizeof(file_size));

        std::ofstream file("received_encrypted.bin", std::ios::binary);
        long total = 0;
        while (total < file_size) {
            int bytes = read(new_socket, buffer, BUFFER_SIZE);
            file.write(buffer, bytes);
            total += bytes;
        }
        file.close();

        decryptFile("received_encrypted.bin", "./Data/Server/received_file.txt");
        std::cout << "[SERVER] File received and decrypted successfully.\n";
    }

    else if (command == "DOWNLOAD") {
        // List files from ./Data/Server
        std::vector<std::string> files;
        std::cout << "\nFiles available for download:\n";
        for (auto &entry : fs::directory_iterator("./Data/Server")) {
            if (fs::is_regular_file(entry.path())) {
                files.push_back(entry.path().filename().string());
            }
        }

        if (files.empty()) {
            std::cout << "No files available.\n";
            close(new_socket);
            close(server_fd);
            return 0;
        }

        for (size_t i = 0; i < files.size(); ++i)
            std::cout << i + 1 << ". " << files[i] << "\n";

        // Send list to client
        std::string fileList;
        for (auto &f : files) fileList += f + "\n";
        send(new_socket, fileList.c_str(), fileList.size(), 0);

        // Wait for selected file index from client
        int index;
        read(new_socket, &index, sizeof(index));

        if (index < 1 || index > (int)files.size()) {
            std::cout << "[SERVER] Invalid file request.\n";
            close(new_socket);
            close(server_fd);
            return 0;
        }

        std::string filepath = "./Data/Server/" + files[index - 1];
        encryptFile(filepath, "server_encrypted.bin");

        std::ifstream inFile("server_encrypted.bin", std::ios::binary);
        inFile.seekg(0, std::ios::end);
        long file_size = inFile.tellg();
        inFile.seekg(0, std::ios::beg);
        send(new_socket, &file_size, sizeof(file_size), 0);

        char data[BUFFER_SIZE];
        while (inFile.read(data, BUFFER_SIZE)) send(new_socket, data, BUFFER_SIZE, 0);
        if (inFile.gcount() > 0) send(new_socket, data, inFile.gcount(), 0);

        inFile.close();
        std::cout << "[SERVER] Sent file " << files[index - 1] << " successfully.\n";
    }

    close(new_socket);
    close(server_fd);
    std::cout << "[SERVER] Connection closed.\n";
    return 0;
}
