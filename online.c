#include "online.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#ifdef _XBOX
#include <winsock2.h>
#include <ws2tcpip.h>
#include <xtl.h>
#define close_socket closesocket
#else
#include <sys/types.h>
#include <sys/socket.h>
#include <netdb.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#define SOCKET int
#define INVALID_SOCKET (-1)
#define SOCKET_ERROR (-1)
#define close_socket close
#endif

static int send_all(int fd, const char *p, unsigned n) {
    while (n) {
        int k = send(fd, p, (int)n, 0);
        if (k <= 0) return 0;
        p += k; n -= (unsigned)k;
    }
    return 1;
}
static int connect_to(Online *o, const char *host, unsigned short port) {
    char service[8]; struct addrinfo hints, *ai=0, *it; SOCKET s=INVALID_SOCKET;
    snprintf(service,sizeof service,"%u",(unsigned)port);
    memset(&hints,0,sizeof hints); hints.ai_socktype=SOCK_STREAM; hints.ai_family=AF_UNSPEC;
    if (getaddrinfo(host,service,&hints,&ai)!=0) return 0;
    for (it=ai; it; it=it->ai_next) {
        s=socket(it->ai_family,it->ai_socktype,it->ai_protocol);
        if (s==INVALID_SOCKET) continue;
        if (connect(s,it->ai_addr,(int)it->ai_addrlen)==0) break;
        close_socket(s); s=INVALID_SOCKET;
    }
    freeaddrinfo(ai); if (s==INVALID_SOCKET) return 0;
    o->socket_fd=(int)s; o->connected=1; return 1;
}
static void set_nonblocking(Online *o) {
#ifdef _XBOX
    { u_long nb=1; ioctlsocket(o->socket_fd,FIONBIO,&nb); }
#else
    { int flags=fcntl(o->socket_fd,F_GETFL,0); if(flags>=0) fcntl(o->socket_fd,F_SETFL,flags|O_NONBLOCK); }
#endif
}
int online_init(Online *o) {
    if(!o) return 0; memset(o,0,sizeof *o); o->socket_fd=-1;
#ifdef _XBOX
    { WSADATA wd; if(WSAStartup(MAKEWORD(2,2),&wd)!=0) return 0; }
#endif
    return 1;
}
void online_close(Online *o) {
    if(!o) return; if(o->connected) close_socket(o->socket_fd);
    o->connected=0; o->socket_fd=-1;
#ifdef _XBOX
    WSACleanup();
#endif
}
int online_host(Online *o,const char *host,unsigned short port) {
    char msg[32]; if(!connect_to(o,host,port)) return 0; o->is_host=1;
    if(!send_all(o->socket_fd,"CREATE\n",7)) { online_close(o); return 0; }
    /* O código da sala chega como primeira linha: ROOM ABC123 */
    if(online_poll(o,msg,sizeof msg)!=1 || strncmp(msg,"ROOM ",5)!=0) { online_close(o); return 0; }
    strncpy(o->room,msg+5,6); o->room[6]=0; set_nonblocking(o); return 1;
}
int online_join(Online *o,const char *host,unsigned short port,const char *room) {
    char msg[32]; if(!room || strlen(room)!=6 || !connect_to(o,host,port)) return 0;
    o->is_host=0; snprintf(msg,sizeof msg,"JOIN %.6s\n",room);
    if(!send_all(o->socket_fd,msg,(unsigned)strlen(msg))) { online_close(o); return 0; }
    if(online_poll(o,msg,sizeof msg)!=1 || strcmp(msg,"OK")!=0) { online_close(o); return 0; }
    strncpy(o->room,room,6); o->room[6]=0; set_nonblocking(o); return 1;
}
int online_send_action(Online *o,int action) {
    char b[32]; int n; if(!o || !o->connected || action<0 || action>255) return 0;
    n=snprintf(b,sizeof b,"ACT %d\n",action); return send_all(o->socket_fd,b,(unsigned)n);
}
int online_send_state(Online *o,const void *data,unsigned size) {
    static const char hex[]="0123456789ABCDEF"; const unsigned char *p=(const unsigned char*)data;
    char head[32], chunk[512]; unsigned i,used; int n;
    if(!o || !o->connected || !o->is_host || size>1500) return 0;
    n=snprintf(head,sizeof head,"STATE %u ",size); if(!send_all(o->socket_fd,head,(unsigned)n)) return 0;
    used=0; for(i=0;i<size;i++){ chunk[used++]=hex[p[i]>>4]; chunk[used++]=hex[p[i]&15]; if(used>500){ if(!send_all(o->socket_fd,chunk,used))return 0; used=0; }}
    if(used && !send_all(o->socket_fd,chunk,used)) return 0;
    return send_all(o->socket_fd,"\n",1);
}
int online_poll(Online *o,char *line,unsigned cap) {
    char c; int n; if(!o || !o->connected || !line || cap<2) return -1;
    for(;;) {
        n=recv(o->socket_fd,&c,1,0);
        if(n==0) { o->connected=0; return -1; }
        if(n<0) {
#ifndef _XBOX
            if(errno==EAGAIN || errno==EWOULDBLOCK) return 0;
#else
            { int e=WSAGetLastError(); if(e==WSAEWOULDBLOCK) return 0; }
#endif
            o->connected=0; return -1;
        }
        if(c=='\n') { unsigned k=o->rx_len; if(k>=cap) k=cap-1; memcpy(line,o->rx,k); line[k]=0; o->rx_len=0; return 1; }
        if(o->rx_len+1<sizeof o->rx) o->rx[o->rx_len++]=c; else { o->connected=0; return -1; }
    }
}
