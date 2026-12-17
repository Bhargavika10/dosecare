
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "ws2_32.lib")
#else
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#endif

#define PORT 8080
#define BUFFER_SIZE 16384

int main(void) {
#ifdef _WIN32
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        printf("Winsock initialization failed.\n");
        return 1;
    }
#endif

    int server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd < 0) {
        printf("Socket creation failed.\n");
        return 1;
    }

    struct sockaddr_in address;
    memset(&address, 0, sizeof(address));

    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    address.sin_port = htons(PORT);

    if (bind(server_fd, (struct sockaddr *)&address,
             sizeof(address)) < 0) {
        printf("Port %d is unavailable.\n", PORT);
        return 1;
    }

    if (listen(server_fd, 10) < 0) {
        printf("Server listen failed.\n");
        return 1;
    }

    printf("DoseCare server started at http://localhost:%d\n", PORT);

    while (1) {
        int client_fd = accept(server_fd, NULL, NULL);
        if (client_fd < 0) continue;

        char request[BUFFER_SIZE];
        memset(request, 0, sizeof(request));

        int received = recv(client_fd, request,
                            sizeof(request) - 1, 0);

        if (received > 0) {
            FILE *file = fopen("index.html", "rb");

            if (file) {
                char response_header[256];
                fseek(file, 0, SEEK_END);
                long file_size = ftell(file);
                rewind(file);

                snprintf(response_header, sizeof(response_header),
                    "HTTP/1.1 200 OK\r\n"
                    "Content-Type: text/html; charset=UTF-8\r\n"
                    "Content-Length: %ld\r\n"
                    "Connection: close\r\n\r\n",
                    file_size);

                send(client_fd, response_header,
                     (int)strlen(response_header), 0);

                char buffer[4096];
                size_t count;

                while ((count = fread(buffer, 1,
                         sizeof(buffer), file)) > 0) {
                    send(client_fd, buffer, (int)count, 0);
                }

                fclose(file);
            } else {
                const char *error =
                    "HTTP/1.1 404 Not Found\r\n"
                    "Content-Length: 9\r\n\r\nNot Found";
                send(client_fd, error, (int)strlen(error), 0);
            }
        }

#ifdef _WIN32
        closesocket(client_fd);
#else
        close(client_fd);
#endif
    }

#ifdef _WIN32
    closesocket(server_fd);
    WSACleanup();
#else
    close(server_fd);
#endif

    return 0;
}
