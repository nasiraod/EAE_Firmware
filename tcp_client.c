/* tcp_client.c
 *
 * Sends one command to the EAE_Firmware TCP interface (main.cpp's
 * IPC_THREAD, port 5656) and prints the response.
 *
 * Usage:
 *   ./tcp_client                 (sends "help")
 *   ./tcp_client "SP, 25"
 *   ./tcp_client "MEAS, 30"
 *   ./tcp_client IGN0
 */
#include <stdio.h>

#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#include <unistd.h>

#include <string.h>

#define IP "127.0.0.1"
#define PORT 5656

int main(int argc, char *argv[])
{
        int s;
        struct sockaddr_in sserver;
        char data[256];
        char buf[10240];
        ssize_t bytes_read;

        snprintf(data, sizeof(data), "%s\n", argc > 1 ? argv[1] : "help");

        s = socket(AF_INET, SOCK_STREAM, 0);
        if(s < 0)
        {
                printf("socket()\n");
                return -1;
        }

        sserver.sin_addr.s_addr = inet_addr(IP);
        sserver.sin_port = htons(PORT);
        sserver.sin_family = AF_INET;

        if(connect(s, (struct sockaddr*)&sserver, sizeof(sserver)) != 0)
        {
                printf("connect()\n");
                close(s);
                return -1;
        }

        if(write(s, data, strlen(data)) < 0)
        {
                printf("write()\n");
                close(s);
                return -1;
        }

        bytes_read = read(s, buf, sizeof(buf) - 1);
        close(s);

        if(bytes_read < 0)
        {
                printf("read()\n");
                return -1;
        }
        buf[bytes_read] = '\0';

        printf("\n%s\n", buf);
        return 0;
}
