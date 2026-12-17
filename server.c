
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "ws2_32.lib")
typedef SOCKET socket_t;
#define CLOSE_SOCKET closesocket
#else
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
typedef int socket_t;
#define CLOSE_SOCKET close
#endif

#define PORT 8080
#define BUFFER_SIZE 65536

void send_response(socket_t client, const char *type,
                   const char *body, int status) {
    char header[512];

    sprintf(header,
        "HTTP/1.1 %d OK\r\n"
        "Content-Type: %s\r\n"
        "Access-Control-Allow-Origin: *\r\n"
        "Access-Control-Allow-Methods: GET, POST, OPTIONS\r\n"
        "Access-Control-Allow-Headers: Content-Type\r\n"
        "Content-Length: %zu\r\n"
        "Connection: close\r\n\r\n",
        status, type, strlen(body));

    send(client, header, (int)strlen(header), 0);
    send(client, body, (int)strlen(body), 0);
}

void handle_request(socket_t client) {
    char request[BUFFER_SIZE] = {0};
    int received = recv(client, request, BUFFER_SIZE - 1, 0);

    if (received <= 0) return;

    char method[16] = {0};
    char path[256] = {0};

    sscanf(request, "%15s %255s", method, path);

    if (strcmp(method, "OPTIONS") == 0) {
        send_response(client, "text/plain", "", 200);
    }

    else if (strcmp(method, "GET") == 0 &&
             strcmp(path, "/api/medicines") == 0) {

        FILE *file = fopen("medicines.json", "r");

        if (file) {
            char data[BUFFER_SIZE] = {0};
            size_t size = fread(data, 1, sizeof(data) - 1, file);
            data[size] = '\0';
            fclose(file);
            send_response(client, "application/json", data, 200);
        } else {
            send_response(client, "application/json", "[]", 200);
        }
    }

    else if (strcmp(method, "POST") == 0 &&
             strcmp(path, "/api/medicines") == 0) {

        char *body = strstr(request, "\r\n\r\n");

        if (!body) {
            send_response(client, "application/json",
                          "{\"error\":\"Invalid request\"}", 400);
            return;
        }

        body += 4;

        char *length_header = strstr(request, "Content-Length:");

        if (!length_header) {
            send_response(client, "application/json",
                          "{\"error\":\"Missing content length\"}", 400);
            return;
        }

        int content_length = atoi(length_header + 15);

        int header_size = (int)(body - request);
        int body_received = received - header_size;

        while (body_received < content_length &&
               body_received < BUFFER_SIZE - header_size - 1) {

            int n = recv(client, body + body_received,
                         content_length - body_received, 0);

            if (n <= 0) break;
            body_received += n;
        }

        if (content_length <= 0 ||
            content_length >= BUFFER_SIZE - header_size ||
            body_received != content_length) {
            send_response(client, "application/json",
                          "{\"error\":\"Invalid data size\"}", 400);
            return;
        }

        body[content_length] = '\0';

        FILE *file = fopen("medicines.json", "w");

        if (file) {
            fwrite(body, 1, content_length, file);
            fclose(file);

            send_response(client, "application/json",
                          "{\"message\":\"Medicines saved successfully\"}", 200);
        } else {
            send_response(client, "application/json",
                          "{\"error\":\"Could not save data\"}", 500);
        }
    }

    else if (strcmp(method, "GET") == 0 &&
             (strcmp(path, "/") == 0 ||
              strcmp(path, "/index.html") == 0)) {

        FILE *file = fopen("index.html", "rb");

        if (file) {
            char page[BUFFER_SIZE] = {0};
            size_t size = fread(page, 1, sizeof(page) - 1, file);
            page[size] = '\0';
            fclose(file);
            send_response(client, "text/html; charset=utf-8", page, 200);
        } else {
            send_response(client, "text/plain",
                          "index.html not found", 404);
        }
    }

    else {
        send_response(client, "application/json",
                      "{\"error\":\"Not found\"}", 404);
    }
}

int main(void) {

#ifdef _WIN32
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        printf("Winsock initialization failed.\n");
        return 1;
    }
#endif

    socket_t server = socket(AF_INET, SOCK_STREAM, 0);

    if (server < 0) {
        printf("Socket creation failed.\n");
        return 1;
    }

    struct sockaddr_in address;
    memset(&address, 0, sizeof(address));

    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    address.sin_port = htons(PORT);

    if (bind(server, (struct sockaddr *)&address,
             sizeof(address)) < 0) {
        printf("Port is busy or server could not start.\n");
        CLOSE_SOCKET(server);
        return 1;
    }

    if (listen(server, 10) < 0) {
        printf("Server listening failed.\n");
        CLOSE_SOCKET(server);
        return 1;
    }

    printf("\n====================================\n");
    printf("       MEDIMITRA SERVER STARTED\n");
    printf("====================================\n");
    printf("Website: http://localhost:%d\n", PORT);
    printf("Press Ctrl+C to stop the server.\n\n");

    while (1) {
        socket_t client = accept(server, NULL, NULL);

        if (client >= 0) {
            handle_request(client);
            CLOSE_SOCKET(client);
        }
    }

    CLOSE_SOCKET(server);

#ifdef _WIN32
    WSACleanup();
#endif

    return 0;
}
