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

const unsigned char AES_KEY_256[32] = "thisisaverysecureaeskey12345678";
namespace fs = std::filesystem;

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

int main() {
    int sock = 0;
    struct sockaddr_in serv_addr;
    char buffer[BUFFER_SIZE] = {0};

    sock = socket(AF_INET, SOCK_STREAM, 0);
    serv_addr.sin_family = AF_INET;
    serv_addr.sin_port = htons(PORT);
    inet_pton(AF_INET, "127.0.0.1", &serv_addr.sin_addr);
    connect(sock, (struct sockaddr*)&serv_addr, sizeof(serv_addr));

    std::string username, password;
    std::cout << "Username: ";
    std::cin >> username;
    std::cout << "Password: ";
    std::cin >> password;

    send(sock, username.c_str(), username.size(), 0);
    sleep(1);
    send(sock, password.c_str(), password.size(), 0);

    read(sock, buffer, BUFFER_SIZE);
    std::string response = buffer;
    if (response != "OK") {
        std::cout << "Authentication failed.\n";
        return 0;
    }
    std::cout << "Authentication successful!\n";

    std::cout << "\n1. Upload file\n2. Download file\n> ";
    int choice;
    std::cin >> choice;

    if (choice == 1) {
        std::vector<std::string> files;
        std::string directory = "./Data/Client/";
        std::cout << "\nAvailable files in " << directory << ":\n";

        for (const auto &entry : fs::directory_iterator(directory))
            if (fs::is_regular_file(entry.path()))
                files.push_back(entry.path().filename().string());

        if (files.empty()) {
            std::cout << "No files found in " << directory << "\n";
            return 0;
        }

        for (size_t i = 0; i < files.size(); ++i)
            std::cout << i + 1 << ". " << files[i] << "\n";

        int choiceIndex;
        std::cout << "\nSelect a file by number: ";
        std::cin >> choiceIndex;
        if (choiceIndex < 1 || choiceIndex > (int)files.size()) {
            std::cout << "Invalid choice!\n";
            return 0;
        }

        std::string filename = directory + files[choiceIndex - 1];
        encryptFile(filename, "encrypted_upload.bin");

        std::ifstream inFile("encrypted_upload.bin", std::ios::binary);
        inFile.seekg(0, std::ios::end);
        long size = inFile.tellg();
        inFile.seekg(0, std::ios::beg);

        std::string cmd = "UPLOAD";
        send(sock, cmd.c_str(), cmd.size(), 0);
        send(sock, &size, sizeof(size), 0);

        char data[BUFFER_SIZE];
        while (inFile.read(data, BUFFER_SIZE)) send(sock, data, BUFFER_SIZE, 0);
        if (inFile.gcount() > 0) send(sock, data, inFile.gcount(), 0);

        std::cout << "Encrypted file sent successfully.\n";
    }

    else if (choice == 2) {
        std::string cmd = "DOWNLOAD";
        send(sock, cmd.c_str(), cmd.size(), 0);

        // Receive server file list
        std::string fileList;
        int bytes = read(sock, buffer, BUFFER_SIZE);
        fileList.assign(buffer, bytes);
        std::cout << "\nFiles on server:\n" << fileList << "\n";

        int fileChoice;
        std::cout << "Select file number to download: ";
        std::cin >> fileChoice;
        send(sock, &fileChoice, sizeof(fileChoice), 0);

        long file_size;
        read(sock, &file_size, sizeof(file_size));

        std::ofstream outFile("downloaded_encrypted.bin", std::ios::binary);
        long total = 0;
        while (total < file_size) {
            int bytes = read(sock, buffer, BUFFER_SIZE);
            outFile.write(buffer, bytes);
            total += bytes;
        }
        outFile.close();
        decryptFile("downloaded_encrypted.bin", "downloaded_file.txt");
        std::cout << "File downloaded and decrypted successfully.\n";
    }

    close(sock);
    return 0;
}
