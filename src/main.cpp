#include <iostream>
#include <cstdlib>
#include <string>
#include <cstring>
#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <netdb.h> 
#include <thread>
#include <vector>
#include <map>
#include <mutex>

std::map<std::string, std::string> store;
std::mutex store_mutex;

std::vector<std::string> parse_command(const std::string &data){
  std::vector<std::string> args;
  size_t pos = 0;
  
  if(data.empty() || data[pos] != '*') return args;
  size_t end = data.find("\r\n", pos);
  int count = std::stoi(data.substr(pos +1, end - pos -1));
  pos = end + 2;

  for(int i = 0; i < count; i++){
    if(data[pos] != '$') return {};
    end = data.find("\r\n", pos);
    int len = std::stoi(data.substr(pos +1, end - pos -1));
    pos = end + 2;

    args.push_back(data.substr(pos, len));
    pos += len + 2;
  }
  return args;
}

void handle_client(int client_fd){
  char buffer[1024];
  while(true){
    int r = read(client_fd, buffer, sizeof(buffer));
    if(r <= 0)
      break;

    std::vector<std::string> args = parse_command(std::string(buffer, r));
    std::string cmd = args.empty() ? "" : args[0];
    for (char &c : cmd) c = toupper(c);
    
    std::string reply;
    if(cmd == "PING"){
      reply = "+PONG\r\n";
    }else if(cmd == "ECHO" && args.size() > 1){
      reply = "$" + std::to_string(args[1].size()) + "\r\n" + args[1] + "\r\n";
    }else if(cmd == "SET" && args.size() > 2){
      {
        std::lock_guard<std::mutex> lock(store_mutex);
        store[args[1]] = args[2];
      }
      reply = "+OK\r\n";
    }else if(cmd == "GET" && args.size() >1){
      std::lock_guard<std::mutex> lock(store_mutex);
      auto it = store.find(args[1]);
      if(it != store.end()){
        reply = "$" + std::to_string(it->second.size()) + "\r\n" + it->second + "\r\n";
      }else{
        reply = "$-1\r\n";
      }
    }
      
    int sent = send(client_fd, reply.data(), reply.size(), 0);
    if(sent < 0){
      std::cerr << "send failed\n";
      break;
    }
  }
  close(client_fd);
}

int main(int argc, char **argv) {
  // Flush after every std::cout / std::cerr
  std::cout << std::unitbuf;
  std::cerr << std::unitbuf;
  
  int server_fd = socket(AF_INET, SOCK_STREAM, 0);
  if (server_fd < 0) {
   std::cerr << "Failed to create server socket\n";
   return 1;
  }
  
  // Since the tester restarts your program quite often, setting SO_REUSEADDR
  // ensures that we don't run into 'Address already in use' errors
  int reuse = 1;
  if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse)) < 0) {
    std::cerr << "setsockopt failed\n";
    return 1;
  }
  
  struct sockaddr_in server_addr;
  server_addr.sin_family = AF_INET;
  server_addr.sin_addr.s_addr = INADDR_ANY;
  server_addr.sin_port = htons(6379);
  
  if (bind(server_fd, (struct sockaddr *) &server_addr, sizeof(server_addr)) != 0) {
    std::cerr << "Failed to bind to port 6379\n";
    return 1;
  }
  
  int connection_backlog = 5;
  if (listen(server_fd, connection_backlog) != 0) {
    std::cerr << "listen failed\n";
    return 1;
  }
  
  while(true){
    struct sockaddr_in client_addr;
    int client_addr_len = sizeof(client_addr);
    std::cout << "Waiting for a client to connect...\n";

    // You can use print statements as follows for debugging, they'll be visible when running tests.
    std::cout << "Logs from your program will appear here!\n";
    
    int client_fd = accept(server_fd, (struct sockaddr *) &client_addr, (socklen_t *) &client_addr_len);
    if(client_fd < 0){
      std::cerr << "accept failed\n";
      continue;
    }
    std::cout << "Client connected\n";

    std::thread t(handle_client, client_fd);
    t.detach();
  }

  close(server_fd);

  return 0;
}
