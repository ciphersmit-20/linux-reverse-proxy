#include <iostream>
#include <cstring>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <cerrno>
#include<bits/stdc++.h>
using namespace std;
int main() {
//    std::cout << "Linux Reverse Proxy - Starting Project 1!\n";
//    return 0;

    //create a tcp socket
    int server_fd = socket(AF_INET,SOCK_STREAM,0);
    if(server_fd == -1){
        cerr <<"Socket creation failed: "<< strerror(errno)<<"\n";
        return 1;
    }
    cout<< "Socket created.FD: "<<server_fd<<"\n";

    //configure the server address
    sockaddr_in server_address{};
    server_address.sin_family = AF_INET;
    server_address.sin_port = htons(8080);
    server_address.sin_addr.s_addr = htons(INADDR_ANY);

    //allow address reuse
    int opt = -1;
    if(setsockopt(server_fd, SOL_SOCKET,SO_REUSEADDR, &opt,sizeof(opt)) == -1){
        cerr<<"setsocket failed: "<<strerror(errno)<<"\n";
        close(server_fd);
        return 1;
    }

    //bind socket to IP address and port
    if(bind(server_fd, reinterpret_cast<sockaddr*>(&server_address),sizeof(server_address))==-1){
        cerr<<"Bind failed: "<<strerror(errno)<<"\n";
        close(server_fd);
        return 1;
    }
    cout<<"Socekt bound to port 8080\n";

    //start listening
    if(listen(server_fd,128)==-1){
        cerr<<"Listen failed: "<<strerror(errno)<<"\n";
        close(server_fd);
        return 1;
    }
    cout<<"Server listening on port 8080...\n";

    //accept a client
    sockaddr_in client_address{};
    socklen_t client_length = sizeof(client_address);
    int client_fd = accept(
        server_fd,
        reinterpret_cast<sockaddr*>(&client_address),&client_length
    );

    if(client_fd == -1){
        cerr<<"Accept failed: "<<strerror(errno)<<"\n";
        close(server_fd);
        return 1;

    }

    cout<<"Client connected!\n";

    //recieve and echo data
    char buffer[1024];
    while(true){

        ssize_t bytes_received = recv(
            client_fd,
            buffer,
            sizeof(buffer),
            0
        );
        if(bytes_received > 0){
            cout<<"Received "<<bytes_received<<"bytes\n";
            ssize_t total_sent = 0;

            while(total_sent< bytes_received){
                ssize_t bytes_sent = send(
                    client_fd,
                    buffer+ total_sent,
                    bytes_received - total_sent,
                    MSG_NOSIGNAL
                );
                if(bytes_sent == -1){
                    if(errno == EINTR)continue;
                    cerr<<"Send failed: "<<strerror(errno)<<"\n";
                    goto cleanup;
                }

                if(bytes_sent == 0){
                    goto cleanup;
                }
                total_sent+=bytes_sent;
            }
        }else if(bytes_received == 0){
            cout<<"Client disconnected.\n";
            break;
        }else{
            if(errno == EINTR)continue;
            cerr<<"Receive failed: "<<strerror(errno)<<"\n";
            break;
        }
    }
    cleanup:

    // STEP 8: Close file descriptors
    close(client_fd);
    close(server_fd);

    std::cout << "Server stopped.\n";

    return 0;
}