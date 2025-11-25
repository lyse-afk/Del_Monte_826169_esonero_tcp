/*
 * main.c
 *
 * TCP Client - Template for Computer Networks assignment
 *
 * Portable TCP client for Windows, Linux, macOS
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
#include "protocol.h"

void clearwinsock() {
#if defined WIN32
    WSACleanup();
#endif
}

static void print_usage(const char *progname) {
    printf("Uso: %s [-s server] [-p port] -r \"type city\"\n", progname);
    printf("  -s server   Indirizzo IP o hostname del server (default 127.0.0.1)\n");
    printf("  -p port     Porta del server (default %d)\n", DEFAULT_PORT);
    printf("  -r request  Richiesta meteo nel formato \"type city\" (obbligatoria)\n");
}

int main(int argc, char *argv[]) {

    const char *server_name = "127.0.0.1";
    int port = DEFAULT_PORT;
    const char *req_str = NULL;

    // Parsing parametri
    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "-s") == 0 && i + 1 < argc) {
            server_name = argv[++i];
        } else if (strcmp(argv[i], "-p") == 0 && i + 1 < argc) {
            port = atoi(argv[++i]);
            if (port <= 0 || port > 65535) {
                fprintf(stderr, "Porta non valida.\n");
                return 1;
            }
        } else if (strcmp(argv[i], "-r") == 0 && i + 1 < argc) {
            req_str = argv[++i];
        } else {
            print_usage(argv[0]);
            return 1;
        }
    }

    if (req_str == NULL) {
        fprintf(stderr, "Errore: parametro -r obbligatorio.\n");
        print_usage(argv[0]);
        return 1;
    }

#if defined WIN32
    WSADATA wsa_data;
    int wsa_result = WSAStartup(MAKEWORD(2,2), &wsa_data);
    if (wsa_result != 0) {
        fprintf(stderr, "WSAStartup failed with error: %d\n", wsa_result);
        return 1;
    }
#endif

    // Preparazione richiesta
    weather_request_t request;
    memset(&request, 0, sizeof(request));
    request.type = req_str[0];

    const char *city_start = req_str + 1;
    while (*city_start == ' ') city_start++;
    strncpy(request.city, city_start, CITY_MAX_LEN - 1);
    request.city[CITY_MAX_LEN - 1] = '\0';

    // Creazione socket
    int my_socket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (my_socket < 0) {
#if defined WIN32
        fprintf(stderr, "socket() failed, WSA error = %d\n", WSAGetLastError());
#else
        perror("socket() failed");
#endif
        clearwinsock();
        return 1;
    }

    // Risoluzione server
    struct sockaddr_in server_addr;
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons((unsigned short)port);

    struct hostent *host = gethostbyname(server_name);
    if (!host) {
        fprintf(stderr, "gethostbyname() failed for %s\n", server_name);
        closesocket(my_socket);
        clearwinsock();
        return 1;
    }
    memcpy(&server_addr.sin_addr, host->h_addr_list[0], host->h_length);

    // Connessione
    if (connect(my_socket, (struct sockaddr*) &server_addr, sizeof(server_addr)) < 0) {
#if defined WIN32
        fprintf(stderr, "connect() failed, WSA error = %d\n", WSAGetLastError());
#else
        perror("connect() failed");
#endif
        closesocket(my_socket);
        clearwinsock();
        return 1;
    }

    // Invio richiesta
    if (send(my_socket, (char*)&request, sizeof(request), 0) != sizeof(request)) {
        fprintf(stderr, "send() ha inviato un numero di byte diverso dal previsto\n");
        closesocket(my_socket);
        clearwinsock();
        return 1;
    }

    // Ricezione risposta
    weather_response_t response;
    int bytes_recv = recv(my_socket, (char*)&response, sizeof(response), 0);
    if (bytes_recv <= 0) {
        fprintf(stderr, "recv() failed o connessione chiusa prematuramente\n");
        closesocket(my_socket);
        clearwinsock();
        return 1;
    }
    if (bytes_recv != sizeof(response)) {
        fprintf(stderr, "Risposta non valida (dimensione errata)\n");
        closesocket(my_socket);
        clearwinsock();
        return 1;
    }

    // Stampa risultato
    char server_ip_str[64];
#if defined(__APPLE__) || defined(__linux__)
    inet_ntop(AF_INET, &server_addr.sin_addr, server_ip_str, sizeof(server_ip_str));
#else
    strcpy(server_ip_str, inet_ntoa(server_addr.sin_addr));
#endif
    printf("Ricevuto risultato dal server ip %s. ", server_ip_str);

    if (response.status == STATUS_OK) {
        switch (response.type) {
            case TYPE_TEMP:
                printf("%s: Temperatura = %.1f°C\n", request.city, response.value);
                break;
            case TYPE_HUM:
                printf("%s: Umidità = %.1f%%\n", request.city, response.value);
                break;
            case TYPE_WIND:
                printf("%s: Vento = %.1f km/h\n", request.city, response.value);
                break;
            case TYPE_PRESS:
                printf("%s: Pressione = %.1f hPa\n", request.city, response.value);
                break;
            default:
                printf("Risposta non valida\n");
                break;
        }
    } else if (response.status == STATUS_CITY_NOT_FOUND) {
        printf("Città non disponibile\n");
    } else if (response.status == STATUS_BAD_REQUEST) {
        printf("Richiesta non valida\n");
    } else {
        printf("Risposta non valida\n");
    }

    closesocket(my_socket);
    clearwinsock();
    printf("Client terminated.\n");
    return 0;
}
