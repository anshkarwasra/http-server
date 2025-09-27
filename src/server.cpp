#include <cstdio>
#include <iostream>
#include <cstdlib>
#include <sstream>
#include <string>
#include <cstring>
#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <vector>
#include <thread>


// parsing HTTP requests


std::vector<std::string> splitString(std::string inputString,char split) {
  std::vector<std::string> splitString;
  std::stringstream ss(inputString);
  std::string token;
  while(std::getline(ss,token,split)){
    splitString.push_back(token);
  }
  return  splitString;
}

void sendDataTOclient(int clientSocket,std::string data){
  std::string responseString = data;
  const char* responseBuffer = responseString.c_str();  // creating a pointer buffer pointing to the server response 
  size_t lenght = responseString.size(); // size of the response buffer
  
  size_t lenSent = send(clientSocket,responseBuffer,lenght,0);
  if (lenSent != lenght){
    std::cout<<"buffer was not sent !";
  }
}


std::string getResponseFromClient(int server) {
  // inputs client socket id via which it would listen to its requests
  std::vector<char> buffer(4096);
  int n;
  std::string requestData;
  ssize_t bytes_received;
  while(true){
    bytes_received = recv(server,buffer.data(),buffer.size(),0);
    if (bytes_received > 0) {
      requestData.append(buffer.data(),bytes_received);
      if (requestData.find("\r\n\r\n") != std::string::npos){
        break;
      }
    }
    else if (bytes_received == 0){
      std::cout<<"client disconnected before sending full request";
      break;
    }
    else {
      std::cout<<"some error occured!";
      perror("recv failed");
      return "";
    }

  }
  return requestData;
}

void sendCorrectResToClient(std::string res,int client) {
  // old approch 
  // std::vector<std::string> httpRequest= splitString(splitString(res,'\r')[0],' ');
  // std::string httpVersion = httpRequest[2];
  // std::string endPoint = httpRequest[1];


  // new approch
  std::string::size_type end_of_headers_pos = res.find("\r\n\r\n");
  std::string header_string = res.substr(0,end_of_headers_pos);
  std::string::size_type requsetBreakPoint = header_string.find("\r\n");
  std::vector<std::string> requsetStream = splitString(header_string.substr(0,requsetBreakPoint),' ');
  std::string header = header_string.substr(requsetBreakPoint+1,header_string.length()-1);
  std::string httpVersion = requsetStream[2];
  std::string endPoint = requsetStream[1];
  if (endPoint == "/") {
    sendDataTOclient(client,httpVersion+" 200 OK\r\n\r\n");
  }
  else if (endPoint.find("/echo") != std::string::npos) {

    std::string data = splitString(endPoint,'/')[2];
    std::string res = httpVersion + " 200 OK\r\n"+"Content-Type:text/plain\r\nContent-Length:"+std::to_string(data.length())+"\r\n\r\n"+data;
    sendDataTOclient(client,res);
  }
  else if (endPoint == "/user-agent"){
    std::string userAgent = header.substr(header.find("User-Agent")+12,header.length()+1);
    std::cout<<"user agent is :- "+userAgent+'\n';
    sendDataTOclient(client,httpVersion+" 200 OK\r\nContent-Type: text/plain\r\nContent-length: "+std::to_string(userAgent.length())+"\r\n\r\n"+userAgent);
  }
  else {
    sendDataTOclient(client,httpVersion+" 404 Not Found\r\n\r\n");
  }
}




void handle_client(int client_socket) {
  // logic to handle client TODO: ship above functions into this function to handle single TCP connection.
  std::string res = getResponseFromClient(client_socket);
  sendCorrectResToClient(res,client_socket);
}



int main(int argc, char **argv) {
  // Flush after every std::cout / std::cerr
  std::cout << std::unitbuf;
  std::cerr << std::unitbuf;
  
  // You can use print statements as follows for debugging, they'll be visible when running tests.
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
  if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse)) < 0) {
    std::cerr << "setsockopt failed\n";
    return 1;
  }
  
  struct sockaddr_in server_addr;
  server_addr.sin_family = AF_INET;
  server_addr.sin_addr.s_addr = INADDR_ANY;
  server_addr.sin_port = htons(4221);
  
  if (bind(server_fd, (struct sockaddr *) &server_addr, sizeof(server_addr)) != 0) {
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
    int client_socket = accept(server_fd, (struct sockaddr *) &client_addr, (socklen_t *) &client_addr_len);
    if (client_socket  < 0) {
      perror("accept failed");
    }
    std::thread client_handler(handle_client,client_socket);
    client_handler.detach(); // detach so that tread can run independently. 
  }
  // std::string res = getResponseFromClient(client_socket);
  // // std::cout << res << '\n';
  // sendCorrectResToClient(res,client_socket);
  close(server_fd);

  return 0;
}
