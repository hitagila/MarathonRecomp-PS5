/* Marathon Recompiled PS5 - temperature helper payload.
 *
 * A title is refused the console's temperature readings (libkernel gives it
 * sceKernelGetCpuTemperature and sceKernelGetSocSensorTemperature, and they
 * fail). A payload run by elfldr may read them. The game embeds this ELF and
 * sends it to elfldr (127.0.0.1:9021) the first time its debug overlay
 * (L3+R3) needs temperatures; it then connects here and asks once a second.
 *
 * Protocol, on 127.0.0.1:9033: the client sends one byte, the helper answers
 * one line "<cpu C> <soc C>\n" (-1 for a reading that failed). It serves one
 * client and exits when that client disconnects, or when none connects within
 * 30 seconds. A second copy cannot bind the port and exits at once.
 */
#include <netinet/in.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

int sceKernelGetCpuTemperature(int *);
int sceKernelGetSocSensorTemperature(int, int *);

#define TEMPD_PORT 9033

int
main(void) {
  int server = socket(AF_INET, SOCK_STREAM, 0);
  if (server < 0)
    return 1;

  struct sockaddr_in addr;
  memset(&addr, 0, sizeof(addr));
  addr.sin_family = AF_INET;
  addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  addr.sin_port = htons(TEMPD_PORT);
  if (bind(server, (struct sockaddr *)&addr, sizeof(addr)) != 0 || listen(server, 1) != 0) {
    close(server);
    return 0;
  }

  struct pollfd pfd = {server, POLLIN, 0};
  if (poll(&pfd, 1, 30000) <= 0) {
    close(server);
    return 0;
  }

  int client = accept(server, NULL, NULL);
  close(server);
  if (client < 0)
    return 1;

  char request;
  while (recv(client, &request, 1, 0) == 1) {
    int cpu = -1, soc = -1, t = 0;
    if (sceKernelGetCpuTemperature(&t) == 0)
      cpu = t;
    if (sceKernelGetSocSensorTemperature(0, &t) == 0)
      soc = t;

    char line[32];
    int len = snprintf(line, sizeof(line), "%d %d\n", cpu, soc);
    if (send(client, line, (size_t)len, 0) != len)
      break;
  }

  close(client);
  return 0;
}
