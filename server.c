#define _GNU_SOURCE
#define _POSIX_C_SOURCE 200809L
#include <arpa/inet.h>
#include <ctype.h>
#include <errno.h>
#include <netinet/in.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define MAX_REQ (5 * 1024 * 1024)
#define DATA_FILE "reports.jsonl"

static void send_all(int fd, const char *s) {
    size_t n = strlen(s), off = 0;
    while (off < n) {
        ssize_t w = send(fd, s + off, n - off, 0);
        if (w <= 0) return;
        off += (size_t)w;
    }
}
static void response(int fd, int code, const char *status, const char *type, const char *body) {
    char h[512];
    size_t n = strlen(body);
    snprintf(h, sizeof(h),
      "HTTP/1.1 %d %s\r\nContent-Type: %s\r\nContent-Length: %zu\r\n"
      "Access-Control-Allow-Origin: *\r\nAccess-Control-Allow-Headers: Content-Type\r\n"
      "Access-Control-Allow-Methods: GET, POST, OPTIONS\r\nConnection: close\r\n\r\n",
      code, status, type, n);
    send_all(fd, h); send_all(fd, body);
}
static void json_error(int fd, const char *msg) {
    char b[512]; snprintf(b, sizeof(b), "{\"error\":\"%s\"}", msg);
    response(fd, 400, "Bad Request", "application/json", b);
}
static char *json_value(const char *body, const char *key) {
    static char val[4][MAX_REQ];
    static int slot = 0;
    char *out = val[(slot++) % 4]; out[0] = 0;
    char needle[128]; snprintf(needle, sizeof(needle), "\"%s\"", key);
    const char *p = strstr(body, needle);
    if (!p) return out;
    p = strchr(p, ':'); if (!p) return out; p++;
    while (*p && isspace((unsigned char)*p)) p++;
    if (*p != '"') return out;
    p++;
    size_t i=0;
    while (*p && *p!='"' && i<8190) {
        if (*p=='\\' && p[1]) { p++; if (*p=='n') out[i++]=' '; else out[i++]=*p++; }
        else out[i++]=*p++;
    }
    out[i]=0; return out;
}
static void escape_json(const char *src, char *dst, size_t cap) {
    size_t j=0;
    for (size_t i=0; src[i] && j+3<cap; i++) {
        unsigned char c=(unsigned char)src[i];
        if (c=='"' || c=='\\') { dst[j++]='\\'; dst[j++]=(char)c; }
        else if (c=='\n' || c=='\r') dst[j++]=' ';
        else if (c>=32) dst[j++]=(char)c;
    }
    dst[j]=0;
}
static int contains_ci(const char *a, const char *b) {
    if (!*b) return 0;
    size_t n=strlen(b);
    for (; *a; a++) if (!strncasecmp(a,b,n)) return 1;
    return 0;
}
static void handle(int fd) {
    char *req=calloc(1, MAX_REQ+1);
    if (!req) { close(fd); return; }
    size_t used=0;
    while (used<MAX_REQ) {
        ssize_t n=recv(fd, req+used, MAX_REQ-used, 0);
        if (n<=0) break;
        used+=(size_t)n; req[used]=0;
        char *head_end=strstr(req,"\r\n\r\n");
        if (head_end) {
            size_t header_len=(size_t)(head_end+4-req);
            size_t content_len=0;
            char *cl=strcasestr(req,"Content-Length:");
            if (cl && cl<head_end) content_len=(size_t)strtoul(cl+15,NULL,10);
            if (used>=header_len+content_len) break;
        }
    }
    char method[16]="", path[256]="";
    sscanf(req,"%15s %255s",method,path);
    char *body=strstr(req,"\r\n\r\n"); body=body?body+4:"";
    if (!strcmp(method,"OPTIONS")) response(fd,204,"No Content","text/plain","");
    else if (!strcmp(path,"/health")) response(fd,200,"OK","application/json","{\"status\":\"ok\",\"service\":\"PSG CAMPUS FIND C backend\"}");
    else if (!strcmp(path,"/api/reports") && !strcmp(method,"GET")) {
        FILE *f=fopen(DATA_FILE,"r");
        char *out=calloc(1,MAX_REQ);
        if (!out) { response(fd,500,"Error","application/json","[]"); }
        else {
            strcpy(out,"[");
            if (f) {
                static char line[MAX_REQ]; int first=1;
                while (fgets(line,sizeof(line),f)) {
                    size_t have=strlen(out), add=strlen(line);
                    if (have+add+4>=MAX_REQ) break;
                    if (!first) strcat(out,",");
                    strcat(out,line); first=0;
                }
                fclose(f);
            }
            strcat(out,"]"); response(fd,200,"OK","application/json",out); free(out);
        }
    }
    else if (!strcmp(path,"/api/reports") && !strcmp(method,"POST")) {
        char type[128],item[512],cat[256],color[256],desc[2048],loc[512],date[128];
        static char photo[MAX_REQ];
        escape_json(json_value(body,"type"),type,sizeof(type));
        escape_json(json_value(body,"item"),item,sizeof(item));
        escape_json(json_value(body,"category"),cat,sizeof(cat));
        escape_json(json_value(body,"color"),color,sizeof(color));
        escape_json(json_value(body,"description"),desc,sizeof(desc));
        escape_json(json_value(body,"location"),loc,sizeof(loc));
        escape_json(json_value(body,"date"),date,sizeof(date));
        escape_json(json_value(body,"photo"),photo,sizeof(photo));
        if ((!strcmp(type,"lost") && !*item) || (!strcmp(type,"found") && !*item)) {
            json_error(fd,"Please provide an item name.");
        } else {
            long id=(long)time(NULL)*1000L+(long)(getpid()%1000);
            FILE *f=fopen(DATA_FILE,"a");
            if (!f) response(fd,500,"Server Error","application/json","{\"error\":\"Could not save report\"}");
            else {
                fprintf(f,"{\"id\":%ld,\"type\":\"%s\",\"item\":\"%s\",\"category\":\"%s\",\"color\":\"%s\",\"description\":\"%s\",\"location\":\"%s\",\"date\":\"%s\",\"photo\":\"%s\",\"status\":\"open\",\"created\":%ld}",
                    id,type,item,cat,color,desc,loc,date,photo,(long)time(NULL));
                fputc('\n',f); fclose(f);
                char out[256]; snprintf(out,sizeof(out),"{\"success\":true,\"id\":%ld}",id);
                response(fd,201,"Created","application/json",out);
            }
        }
    }
    else if (!strcmp(path,"/api/reports/return") && !strcmp(method,"POST")) {
        json_error(fd,"Return-status updates are available in the staff demo UI; persistent admin workflow is part of the next production integration.");
    }
    else {
        const char *file = !strcmp(path,"/") ? "public/index.html" :
            (!strncmp(path,"/public/",8) ? path+1 : NULL);
        if (file) {
            FILE *f=fopen(file,"rb");
            if (!f) response(fd,404,"Not Found","text/plain","Not found");
            else {
                fseek(f,0,SEEK_END); long sz=ftell(f); rewind(f);
                char *data=malloc((size_t)sz+1);
                if (!data) { fclose(f); response(fd,500,"Error","text/plain","Memory error"); }
                else {
                    fread(data,1,(size_t)sz,f); data[sz]=0; fclose(f);
                    const char *ct=strstr(file,".css")?"text/css":strstr(file,".js")?"application/javascript":strstr(file,".svg")?"image/svg+xml":"text/html";
                    response(fd,200,"OK",ct,data); free(data);
                }
            }
        } else response(fd,404,"Not Found","application/json","{\"error\":\"Not found\"}");
    }
    free(req); close(fd);
}
int main(void) {
    signal(SIGPIPE,SIG_IGN);
    const char *p=getenv("PORT"); int port=p?atoi(p):8080;
    int s=socket(AF_INET,SOCK_STREAM,0);
    if (s<0) { perror("socket"); return 1; }
    int yes=1; setsockopt(s,SOL_SOCKET,SO_REUSEADDR,&yes,sizeof(yes));
    struct sockaddr_in a; memset(&a,0,sizeof(a));
    a.sin_family=AF_INET; a.sin_addr.s_addr=htonl(INADDR_ANY); a.sin_port=htons((unsigned short)port);
    if (bind(s,(struct sockaddr*)&a,sizeof(a))<0 || listen(s,32)<0) { perror("bind/listen"); return 1; }
    printf("PSG CAMPUS FIND listening on %d\n",port); fflush(stdout);
    for (;;) { int c=accept(s,NULL,NULL); if(c>=0) handle(c); }
    close(s); return 0;
}
