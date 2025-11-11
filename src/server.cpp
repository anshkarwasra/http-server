#include <arpa/inet.h>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <netdb.h>
#include <sstream>
#include <string>
#include <sys/socket.h>
#include <sys/types.h>
#include <thread>
#include <unistd.h>
#include <vector>

namespace fs = std::filesystem;

// declaring global variables
std::string DIR = "";
// parsing HTTP requests

std::string readFile(const fs::path &filePath) {
  std::ifstream inputFile(filePath, std::ios::binary);
  if (!inputFile.is_open()) {
    return "REad FIle Operation Was Not SuccesFull!";
  }
  auto fileSize = fs::file_size(filePath);
  std::string content;
  content.resize(fileSize);
  inputFile.read(&content[0], fileSize);
  return content;
}

bool writeFile(const fs::path &filePath, const std::string &content) {
  std::ofstream file(filePath, std::ios::binary | std::ios::trunc);

  if (!file.is_open()) {
    std::cerr << "Error: failed to open file for writing: " << filePath
              << std::endl;
    return false;
  }
  file.write(content.data(), content.length());
  return true;
}

std::vector<std::string> splitString(std::string inputString, char split) {
  std::vector<std::string> splitString;
  std::stringstream ss(inputString);
  std::string token;
  while (std::getline(ss, token, split)) {
    splitString.push_back(token);
  }
  return splitString;
}

void sendDataTOclient(int clientSocket, std::string data) {
  std::string responseString = data;
  const char *responseBuffer =
      responseString
          .c_str(); // creating a pointer buffer pointing to the server response
  size_t lenght = responseString.size(); // size of the response buffer

  size_t lenSent = send(clientSocket, responseBuffer, lenght, 0);
  if (lenSent != lenght) {
    std::cout << "buffer was not sent !";
  }
}

std::string getResponseFromClient(int server) {
  // inputs client socket id via which it would listen to its requests
  std::vector<char> buffer(4096);
  int n;
  std::string requestData;
  ssize_t bytes_received;
  while (true) {
    bytes_received = recv(server, buffer.data(), buffer.size(), 0);
    if (bytes_received > 0) {
      requestData.append(buffer.data(), bytes_received);
      if (requestData.find("\r\n\r\n") != std::string::npos) {
        break;
      }
    } else if (bytes_received == 0) {
      std::cout << "client disconnected before sending full request";
      break;
    } else {
      std::cout << "some error occured!";
      perror("recv failed");
      return "";
    }
  }
  return requestData;
}

std::vector<std::string> getCompressionHeader(std::string header) {
  std::string start_marker = "Accept-Encoding:";
  std::string end_marker = "\r\n";

  size_t start_pos = header.find(start_marker) + start_marker.length();
  std::cout << "the start pos is :- " << start_pos << '\n';
  size_t len = header.find(end_marker, start_pos) - start_pos;
  std::string compressionMethod = header.substr(start_pos, len);
  std::vector<std::string> compressionMethodArr = splitString(compressionMethod,',');
  return compressionMethodArr;
}

bool searchVector(std::vector<std::string> inpVec,std::string query){
  for(int i = 0; i < inpVec.size();i++){
    if (inpVec[i] == query){
      return true;
    }
  }
  return false;
}

void sendCorrectResToClient(std::string res, int client) {
  
  std::string::size_type end_of_headers_pos = res.find("\r\n\r\n");
  std::string header_string = res.substr(0, end_of_headers_pos);
  std::string::size_type requsetBreakPoint = header_string.find("\r\n");
  std::vector<std::string> requsetStream =
      splitString(header_string.substr(0, requsetBreakPoint), ' ');
  std::string header =
      header_string.substr(requsetBreakPoint + 1, header_string.length() - 1);
  std::string httpVersion = requsetStream[2];
  std::string endPoint = requsetStream[1];
  std::string method = requsetStream[0];

  if (method == "GET") {
    if (endPoint == "/") {
      sendDataTOclient(client, httpVersion + " 200 OK\r\n\r\n");
      return;
    } else if (endPoint.find("/echo") != std::string::npos) {

      std::vector<std::string> compressionMethod = getCompressionHeader(header_string);
      std::string data = splitString(endPoint, '/')[2];
      std::cout<<"the http version is :- " << httpVersion <<"\n";
      std::string res;
      if (!(searchVector(compressionMethod," gzip"))) {
        res = httpVersion + " 200 OK\r\n" +
                          "Content-Type:text/plain\r\nContent-Length:" +
                          std::to_string(data.length()) + "\r\n\r\n" + data;
      }
      else {
        res = httpVersion + " 200 OK\r\n" +
                          "Content-Type:text/plain\r\nContent-Lenght:"+
                          std::to_string(data.length())+"\r\n"+"Content-Encoding: gzip\r\n\r\n" + data;
      }
      std::cout<<"sending the following data to the client \n "<< res;
      sendDataTOclient(client, res);
      return;
    } else if (endPoint == "/user-agent") {
      std::string userAgent =
          header.substr(header.find("User-Agent") + 12, header.length() + 1);
      std::cout << "user agent is :- " + userAgent + '\n';
      sendDataTOclient(
          client,
          httpVersion +
              " 200 OK\r\nContent-Type: text/plain\r\nContent-length: " +
              std::to_string(userAgent.length()) + "\r\n\r\n" + userAgent);
      return;
    } else if (endPoint.find("/files") != std::string::npos) {
      std::string data = splitString(endPoint, '/')[2];
      std::cout << "target file name is :- " + data << std::endl;
      if (DIR != "") {
        std::cout << "Searching target file in the following dir: \n" + DIR;
        fs::path dir_path(DIR);
        try {
          if (fs::exists(dir_path) && fs::is_directory(dir_path)) {
            std::cout << "YO\n";
            // creating a directory iterator .
            for (const auto &entry : fs::directory_iterator(dir_path)) {
              std::string fileName(entry.path().filename());
              std::cout << fileName + '\n';
              if (fileName == data && entry.is_regular_file()) {
                sendDataTOclient(
                    client, httpVersion +
                                " 200 OK\r\nContent-Type: "
                                "application/octet-stream\r\nContent-Length: " +
                                std::to_string(entry.file_size()) + "\r\n\r\n" +
                                readFile(entry.path()));
                return;
              }
            }
            sendDataTOclient(client, httpVersion + " 404 Not Found\r\n\r\n");
            return;
          }

        } catch (const fs::filesystem_error &e) {
          std::cout << "some shit happened";
          std::cerr << "Error:- " << e.what() << std::endl;
        }
      }
    } else {
      sendDataTOclient(client, httpVersion + " 404 Not Found\r\n\r\n");
      return;
    }
  } else {
    std::cout << "Inside POST Block";
    if (endPoint.find("/files") != std::string::npos) {
      std::cout << "\n Inside /files endpoint in post and DIR is \n" + DIR;

      if (DIR == "") {
        std::cout << "DIR is not defined\n";
        return;
      }
      if (fs::create_directories("." + DIR)) {
        std::cout << "DIR created successsfully!:- " + DIR + "\n";
        std::string fileName = splitString(endPoint, '/')[2];
        std::cout << "The header is :- \n" + header_string;
        std::string start_marker = "Content-Length: ";
        std::string end_marker = "\r\n";
        size_t start_pos =
            header_string.find(start_marker) + start_marker.length();
        size_t end_pos = header_string.find(end_marker, start_pos);
        size_t len = end_pos - start_pos;
        std::string contentLen = header_string.substr(start_pos, len);
        std::cout << "The Content Length is :- " + contentLen << std::endl;
        std::string body = res.substr(end_of_headers_pos + 4);
        std::cout << "The content to be written is:- " + body << std::endl;
        fs::path dirPath(DIR + "/" + fileName);

        if (writeFile(dirPath, body)) {
          sendDataTOclient(client, httpVersion + " 201 Created\r\n\r\n");
        }
      }
    }
  }
}

void handle_client(int client_socket) {
  // logic to handle client TODO: ship above functions into this function to
  // handle single TCP connection.
  std::string res = getResponseFromClient(client_socket);
  sendCorrectResToClient(res, client_socket);
}

int main(int argc, char **argv) {
  // Flush after every std::cout / std::cerr

  for (int i = 0; i < argc; ++i) {
    std::string arg = argv[i];
    // std::cout<<arg;
    if (arg == "--directory") {
      if (i + 1 < argc) {
        DIR = argv[++i];
      }
    }
  }
  std::cout << "\n";
  std::cout << std::unitbuf;
  std::cerr << std::unitbuf;

  // You can use print statements as follows for debugging, they'll be visible
  // when running tests.
  std::cout << "Logs from your program will appear here!\n";

  // Uncomment this block to pass the first stage
  //
  int server_fd = socket(AF_INET, SOCK_STREAM, 0);
  if (server_fd < 0) {
    std::cerr << "Failed to create server socket\n";
    return 1;
  }
  //
  // // Since the tester restarts your program quite often, setting SO_REUSEADDR
  // // ensures that we don't run into 'Address already in use' errors
  int reuse = 1;
  if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse)) <
      0) {
    std::cerr << "setsockopt failed\n";
    return 1;
  }

  struct sockaddr_in server_addr;
  server_addr.sin_family = AF_INET;
  server_addr.sin_addr.s_addr = INADDR_ANY;
  server_addr.sin_port = htons(4221);

  if (bind(server_fd, (struct sockaddr *)&server_addr, sizeof(server_addr)) !=
      0) {
    std::cerr << "Failed to bind to port 4221\n";
    return 1;
  }

  int connection_backlog = 5;
  if (listen(server_fd, connection_backlog) != 0) {
    std::cerr << "listen failed\n";
    return 1;
  }

  struct sockaddr_in client_addr;
  int client_addr_len = sizeof(client_addr);

  std::cout << "Waiting for a client to connect...\n";
  // upgrading current logic to handle multiple TCP connections.
  while (true) {
    int client_socket = accept(server_fd, (struct sockaddr *)&client_addr,
                               (socklen_t *)&client_addr_len);
    if (client_socket < 0) {
      perror("accept failed");
    }
    std::thread client_handler(handle_client, client_socket);
    client_handler.detach(); // detach so that tread can run independently.
  }
  // std::string res = getResponseFromClient(client_socket);
  // // std::cout << res << '\n';
  // sendCorrectResToClient(res,client_socket);
  close(server_fd);

  return 0;
}
