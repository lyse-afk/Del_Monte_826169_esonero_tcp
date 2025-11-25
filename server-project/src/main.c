/*
 * main.c
 *
 * TCP Server - Template for Computer Networks assignment
 *
 * Portable TCP server for Windows, Linux, macOS
 */

#if defined WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <netdb.h>
#define closesocket close
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <time.h>
#include "protocol.h"

void clearwinsock() {
#if defined WIN32
    WSACleanup();
#endif
}

static void print_usage(const char *progname) {
    printf("Usage: %s [-p port]\n", progname);
    printf("  -p port     Listening port (default %d)\n", DEFAULT_PORT);
}

static int equals_ignore_case(const char *a, const char *b) {
    if (!a || !b) return 0;
    while (*a && *b) {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) return 0;
        ++a; ++b;
    }
    return *a == '\0' && *b == '\0';
}

static int is_supported_city(const char *city) {
    const char *cities[] = {"Bari","Roma","Milano","Napoli","Torino","Palermo","Genova","Bologna","Firenze","Venezia"};
    for (size_t i=0; i<sizeof(cities)/sizeof(cities[0]); ++i) {
        if (equals_ignore_case(city, cities[i])) return 1;
    }
    return 0;
}

static float float_rand(float min, float max) {
    return min + ((float)rand()/RAND_MAX) * (max - min);
}

float get_temperature(void) { return float_rand(-10.0f,40.0f); }
float get_humidity(void)    { return float_rand(20.0f,100.0f); }
float get_wind(void)        { return float_rand(0.0f,100.0f); }
float get_pressure(void)    { return float_rand(950.0f,1050.0f); }

int main(int argc, char *argv[]) {
    int port = DEFAULT_PORT;

#if defined WIN32
    WSADATA wsa_data;
    if (WSAStartup(MAKEWORD(2,2), &wsa_data) != 0) {
        fprintf(stderr,"WSAStartup failed\n");
        return 1;
    }
#endif

    // Parsing parametri
    for (int i=1; i<argc; ++i) {
        if (strcmp(argv[i],"-p")==0 && i+1<argc) {
            port = atoi(argv[++i]);
            if (port<=0 || port>65535) { fprintf(stderr,"Invalid port.\n"); return 1; }
        } else { print_usage(argv[0]); return 1; }
    }

    srand((unsigned int)time(NULL));

    int my_socket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (my_socket < 0) {
#if defined WIN32
        fprintf(stderr,"socket() failed, WSA error = %d\n", WSAGetLastError());
#else
        perror("socket() failed");
#endif
        clearwinsock();
        return 1;
    }

    struct sockaddr_in server_addr;
    memset(&server_addr,0,sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons((unsigned short)port);
    server_addr.sin_addr.s_addr = INADDR_ANY;

    if (bind(my_socket,(struct sockaddr*)&server_addr,sizeof(server_addr)) < 0) {
#if defined WIN32
        fprintf(stderr,"bind() failed, WSA error = %d\n", WSAGetLastError());
#else
        perror("bind() failed");
#endif
        closesocket(my_socket);
        clearwinsock();
        return 1;
    }

    if (listen(my_socket, QUEUE_SIZE) < 0) {
#if defined WIN32
        fprintf(stderr,"listen() failed, WSA error = %d\n", WSAGetLastError());
#else
        perror("listen() failed");
#endif
        closesocket(my_socket);
        clearwinsock();
        return 1;
    }

    printf("Server listening on port %d\n", port);

    while (1) {
        struct sockaddr_in client_addr;
        int client_len = sizeof(client_addr);
        int client_socket = accept(my_socket,(struct sockaddr*)&client_addr,&client_len);
        if (client_socket < 0) {
#if defined WIN32
            fprintf(stderr,"accept() failed, WSA error = %d\n", WSAGetLastError());
#else
            perror("accept() failed");
#endif
            continue;
        }

        char client_ip[64];
#if defined(__APPLE__) || defined(__linux__)
        inet_ntop(AF_INET, &client_addr.sin_addr, client_ip, sizeof(client_ip));
#else
        strcpy(client_ip, inet_ntoa(client_addr.sin_addr));
#endif

        weather_request_t request;
        weather_response_t response;
        memset(&request,0,sizeof(request));
        memset(&response,0,sizeof(response));

        int bytes_recv = recv(client_socket,(char*)&request,sizeof(request),0);
        if (bytes_recv <= 0 || bytes_recv != sizeof(request)) {
            fprintf(stderr,"recv() failed or invalid size from %s\n",client_ip);
            closesocket(client_socket);
            continue;
        }

        printf("Richiesta '%c %s' dal client ip %s\n", request.type, request.city, client_ip);


        int type_ok = (request.type==TYPE_TEMP || request.type==TYPE_HUM ||
                       request.type==TYPE_WIND || request.type==TYPE_PRESS);
        int city_ok = is_supported_city(request.city);

        if (!type_ok) {
            response.status = STATUS_BAD_REQUEST;
        } else if (!city_ok) {
            response.status = STATUS_CITY_NOT_FOUND;
        } else {
            response.status = STATUS_OK;
            response.type = request.type;
            switch (request.type) {
                case TYPE_TEMP:  response.value = get_temperature(); break;
                case TYPE_HUM:   response.value = get_humidity(); break;
                case TYPE_WIND:  response.value = get_wind(); break;
                case TYPE_PRESS: response.value = get_pressure(); break;
            }
        }

        if (send(client_socket,(char*)&response,sizeof(response),0) != sizeof(response)) {
            fprintf(stderr,"send() failed to client %s\n", client_ip);
        }

        closesocket(client_socket);
    }

    closesocket(my_socket);
    clearwinsock();
    return 0;
}
