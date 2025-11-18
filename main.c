#include <sys/types.h>
#include <sys/socket.h>
#include <sys/signal.h>
#include <sys/wait.h>
#include <sys/resource.h>
#include <netinet/in.h>
#include <string.h>
#include <stdio.h>
#include <unistd.h>
#include <stdlib.h>
#include <stdbool.h>  // ← ДОБАВЬ ЭТУ СТРОЧКУ!

// Структура для хранения информации о туре
struct Tour {
    char name[50];        // название тура
    double price;         // стоимость
    int duration;         // продолжительность (дни)
    char transport[20];   // вид транспорта
} tours[5];

// Функция для обработки зомби-процессов
void reaper(int sig) {
    int status;
    while (wait3(&status, WNOHANG, NULL) >= 0);
}

// Функция обработки клиента
int process_client(int client_socket) {
    char buffer[256];
    char response[512];
    ssize_t bytes_received;
    double client_budget;
    int i, found;

    while (true) {
        // Получаем бюджет от клиента
        bytes_received = recv(client_socket, buffer, sizeof(buffer) - 1, 0);
        if (bytes_received <= 0) {
            printf("Client disconnected or error\n");
            break;
        }
        buffer[bytes_received] = '\0';

        // Преобразуем строку в число
        client_budget = atof(buffer);
        printf("Client budget: $%.2f\n", client_budget);

        // Ищем подходящие туры
        response[0] = '\0';
        found = 0;

        for (i = 0; i < 5; i++) {
            if (tours[i].price <= client_budget) {
                if (found > 0) {
                    strcat(response, ", ");
                }
                char tour_info[100];
                snprintf(tour_info, sizeof(tour_info), "%s ($%.2f)",
                         tours[i].name, tours[i].price);
                strcat(response, tour_info);
                found++;
            }
        }

        // Формируем ответ
        if (found == 0) {
            snprintf(response, sizeof(response),
                     "No tours found within your budget of $%.2f", client_budget);
        } else {
            char header[100];
            snprintf(header, sizeof(header),
                     "Found %d tours within $%.2f: ", found, client_budget);
            char temp[512];
            strcpy(temp, header);
            strcat(temp, response);
            strcpy(response, temp);
        }

        printf("Sending to client: %s\n", response);
        send(client_socket, response, strlen(response) + 1, 0);
    }

    close(client_socket);
    return 0;
}

void print_connection(int client_num) {
    if (client_num)
        printf("Client %d connected\n", client_num);
    else
        printf("No clients connected\n");
}

int main() {
    int client_count = 0;

    // ИНИЦИАЛИЗАЦИЯ КАТАЛОГА ТУРОВ
    // Тур 0
    strcpy(tours[0].name, "Paris Romantic Getaway");
    tours[0].price = 1200.50;
    tours[0].duration = 7;
    strcpy(tours[0].transport, "Airplane");

    // Тур 1
    strcpy(tours[1].name, "Italian Adventure");
    tours[1].price = 950.75;
    tours[1].duration = 10;
    strcpy(tours[1].transport, "Bus");

    // Тур 2
    strcpy(tours[2].name, "Greek Islands Cruise");
    tours[2].price = 1800.00;
    tours[2].duration = 14;
    strcpy(tours[2].transport, "Ship");

    // Тур 3
    strcpy(tours[3].name, "Alps Hiking Tour");
    tours[3].price = 650.25;
    tours[3].duration = 5;
    strcpy(tours[3].transport, "Train");

    // Тур 4
    strcpy(tours[4].name, "Baltic Sea Circuit");
    tours[4].price = 1450.00;
    tours[4].duration = 12;
    strcpy(tours[4].transport, "Bus");

    // Выводим каталог для информации
    printf("=== Tour Server Started ===\n");
    printf("Available Tours:\n");
    for (int i = 0; i < 5; i++) {
        printf("%d. %s - $%.2f - %d days - %s\n",
               i + 1, tours[i].name, tours[i].price,
               tours[i].duration, tours[i].transport);
    }
    printf("Server is listening on port 7500...\n");
    printf("============================\n");

    // НАСТРОЙКА СЕТЕВОГО СОКЕТА
    struct sockaddr_in server_addr;
    int server_socket, client_socket, rc;

    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(7500);
    server_addr.sin_addr.s_addr = htonl(INADDR_ANY);

    // СОЗДАНИЕ И НАСТРОЙКА СЕРВЕРА
    server_socket = socket(AF_INET, SOCK_STREAM, 0);
    if (server_socket < 0) {
        perror("Socket creation failed");
        exit(1);
    }

    rc = bind(server_socket, (struct sockaddr*)&server_addr, sizeof(server_addr));
    if (rc < 0) {
        perror("Bind failed");
        exit(1);
    }

    rc = listen(server_socket, 5);
    if (rc < 0) {
        perror("Listen failed");
        exit(1);
    }

    // Настраиваем обработчик сигнала для зомби-процессов
    signal(SIGCHLD, reaper);

    // ГЛАВНЫЙ ЦИКЛ СЕРВЕРА
    while (true) {
        client_socket = accept(server_socket, NULL, NULL);
        if (client_socket < 0) {
            perror("Accept failed");
            continue;
        }

        client_count++;
        print_connection(client_count);

        // СОЗДАЕМ ДОЧЕРНИЙ ПРОЦЕСС ДЛЯ КАЖДОГО КЛИЕНТА
        pid_t pid = fork();

        if (pid == 0) {
            // ДОЧЕРНИЙ ПРОЦЕСС - обрабатываем клиента
            close(server_socket);  // Закрываем слушающий сокет (не нужен)
            int result = process_client(client_socket); // Работаем с клиентом
            close(client_socket);  // Закрываем клиентский сокет
            exit(result);          // Завершаем процесс
        }
        else if (pid > 0) {
            // РОДИТЕЛЬСКИЙ ПРОЦЕСС - продолжаем слушать
            close(client_socket);  // Закрываем клиентский сокет (общается дочерний)
        }
        else {
            // ОШИБКА
            perror("Fork failed");
            close(client_socket);
        }
    }

    close(server_socket);
    return 0;
}