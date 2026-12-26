
#include <iostream>
#include <thread>
#include <cstring>
#include <string>
#include <sstream>
#include <vector>
#include <algorithm>
#include <cctype>

#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <cerrno>

using namespace std;

// Represents one HTTP header
struct HttpHeader {
    string name;
    string value;
};

// Remove leading and trailing spaces/tabs
string trim(const string& str) {

    size_t start = str.find_first_not_of(" \t");

    if (start == string::npos)
        return "";

    size_t end = str.find_last_not_of(" \t");

    return str.substr(start, end - start + 1);
}

// Receive HTTP headers until \r\n\r\n is detected
bool read_http_headers(int client_fd, string &request_buffer) {

    const size_t MAX_HEADER_SIZE = 16384; // 16 KB
    char buffer[1024];

    while (true) {

        size_t header_end = request_buffer.find("\r\n\r\n");

        // Complete header section received
        if (header_end != string::npos) {

            if (header_end + 4 > MAX_HEADER_SIZE) {
                cerr << "HTTP headers too large\n";
                return false;
            }

            return true;
        }

        if (request_buffer.size() > MAX_HEADER_SIZE) {
            cerr << "HTTP headers too large\n";
            return false;
        }

        // Receive more TCP bytes
        ssize_t bytes_received = recv(
            client_fd, buffer, sizeof(buffer), 0
        );

        if (bytes_received > 0) {

            request_buffer.append(buffer, bytes_received);

        } else if (bytes_received == 0) {

            cout << "Client disconnected before completing headers\n";
            return false;

        } else {

            if (errno == EINTR)
                continue;

            cerr << "Receive failed: "
                 << strerror(errno) << '\n';

            return false;
        }
    }
}

// Parse individual HTTP headers
bool parse_http_headers(
    const string& headers,
    vector<HttpHeader>& parsed_headers
) {

    // Skip the request line
    size_t pos = headers.find("\r\n");

    if (pos == string::npos)
        return false;

    pos += 2;

    while (true) {

        size_t line_end = headers.find("\r\n", pos);

        if (line_end == string::npos)
            return false;

        // Empty line indicates end of headers
        if (line_end == pos)
            break;

        string line = headers.substr(pos, line_end - pos);

        // Find colon separating header name and value
        size_t colon = line.find(':');

        if (colon == string::npos || colon == 0)
            return false;

        HttpHeader header;

        header.name = line.substr(0, colon);
        header.value = trim(line.substr(colon + 1));

        // HTTP header names are case-insensitive.
        // Store them in lowercase for easier lookup.
        transform(
            header.name.begin(),
            header.name.end(),
            header.name.begin(),
            [](unsigned char c) {
                return static_cast<char>(tolower(c));
            }
        );

        parsed_headers.push_back(header);

        pos = line_end + 2;
    }

    return true;
}

// Handle an individual client
void handle_client(int client_fd) {

    string request_buffer;

    // 1. Receive complete HTTP headers
    bool success = read_http_headers(client_fd, request_buffer);

    if (!success) {
        close(client_fd);
        return;
    }

    size_t header_end = request_buffer.find("\r\n\r\n");

    // 2. Extract only the HTTP header section
    string headers = request_buffer.substr(0, header_end + 4);

    // 3. Display request size information
    cout << "\n========== REQUEST SIZE ==========\n";

    cout << "Total bytes received: "
         << request_buffer.size() << '\n';

    cout << "Header bytes: "
         << header_end + 4 << '\n';

    cout << "Bytes after headers: "
         << request_buffer.size() - (header_end + 4) << '\n';

    cout << "==================================\n";

    // 4. Extract request line
    size_t line_end = headers.find("\r\n");

    string request_line = headers.substr(0, line_end);

    // 5. Parse request line
    istringstream iss(request_line);

    string method, target, version;

    iss >> method >> target >> version;

    if (method.empty() || target.empty() || version.empty()) {

        cerr << "Invalid HTTP request line\n";
        close(client_fd);
        return;
    }

    cout << "\n========== HTTP REQUEST ==========\n";

    cout << "Method: " << method << '\n';
    cout << "Target: " << target << '\n';
    cout << "Version: " << version << '\n';

    cout << "==================================\n";

    // 6. Parse individual HTTP headers
    vector<HttpHeader> parsed_headers;

    if (!parse_http_headers(headers, parsed_headers)) {

        cerr << "Invalid HTTP headers\n";
        close(client_fd);
        return;
    }

    cout << "\n========== PARSED HEADERS ==========\n";

    for (const auto& header : parsed_headers) {

        cout << header.name << " : "
             << header.value << '\n';
    }

    cout << "====================================\n";

    // 7. Close client connection
    close(client_fd);
}

int main() {

    // 1. Create TCP socket
    int server_fd = socket(AF_INET, SOCK_STREAM, 0);

    if (server_fd == -1) {

        cerr << "Socket creation failed: "
             << strerror(errno) << '\n';

        return 1;
    }

    cout << "Socket created. FD: "
         << server_fd << '\n';

    // 2. Configure server address
    sockaddr_in server_address{};

    server_address.sin_family = AF_INET;
    server_address.sin_port = htons(8080);
    server_address.sin_addr.s_addr = htonl(INADDR_ANY);

    // 3. Allow address reuse
    int opt = 1;

    if (setsockopt(
        server_fd,
        SOL_SOCKET,
        SO_REUSEADDR,
        &opt,
        sizeof(opt)
    ) == -1) {

        cerr << "setsockopt failed: "
             << strerror(errno) << '\n';

        close(server_fd);
        return 1;
    }

    // 4. Bind socket
    if (bind(
        server_fd,
        reinterpret_cast<sockaddr*>(&server_address),
        sizeof(server_address)
    ) == -1) {

        cerr << "Bind failed: "
             << strerror(errno) << '\n';

        close(server_fd);
        return 1;
    }

    cout << "Socket bound to port 8080\n";

    // 5. Start listening
    if (listen(server_fd, 128) == -1) {

        cerr << "Listen failed: "
             << strerror(errno) << '\n';

        close(server_fd);
        return 1;
    }

    cout << "Server listening on port 8080...\n";

    // 6. Accept and handle clients
    while (true) {

        sockaddr_in client_address{};
        socklen_t client_length = sizeof(client_address);

        int client_fd = accept(
            server_fd,
            reinterpret_cast<sockaddr*>(&client_address),
            &client_length
        );

        if (client_fd == -1) {

            if (errno == EINTR)
                continue;

            cerr << "Accept failed: "
                 << strerror(errno) << '\n';

            continue;
        }

        cout << "Client connected! FD: "
             << client_fd << '\n';

        thread client_thread(handle_client, client_fd);

        client_thread.detach();
    }

    close(server_fd);

    return 0;
}
