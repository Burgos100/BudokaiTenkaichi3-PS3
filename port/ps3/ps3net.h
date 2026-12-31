/* What the online play's files (gs/net*.c) take for granted of a system with BSD sockets and the PS3's kit does not
   have. Included before anything else in each of them (halbuild.sh, -include). */
#ifndef BT3_PS3_NET_H
#define BT3_PS3_NET_H
#include <fcntl.h>
#include <net/net.h>
#include <net/netdb.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>

int Port_Ps3NetOn(void);                              /* the network library, started once; 0: there is no network */
int Port_Ps3Socket(int domain, int type, int protocol);
int Port_Ps3SockFcntl(int sock, int command, int value); /* F_SETFL is only asked for to make a socket not block */
int Port_Ps3GetAddrInfo(const char *host, const char *port, const struct addrinfo *hints, struct addrinfo **out);
void Port_Ps3FreeAddrInfo(struct addrinfo *list);
/* One request to the matchmaking service: `json` NULL makes it a GET. The answer's text; 0: there was none. */
int Port_Ps3Http(const char *url, const char *json, const char *const *headers, char *out, size_t size);
int closesocket(int sock);

#define socket Port_Ps3Socket
#define fcntl Port_Ps3SockFcntl
#define getaddrinfo Port_Ps3GetAddrInfo
#define freeaddrinfo Port_Ps3FreeAddrInfo
#define MenuTranslation_PortText Port_NetText /* ps3net.c: the few lines net.c fills in */
#endif
