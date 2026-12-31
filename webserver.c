#include <arpa/inet.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <sys/socket.h>
#include <unistd.h>

#define true 1
#define false 0

#define PORT 7999
#define BUFFER_SIZE 1024

/* minimal http/1.1 request parser using common string_view implementation. This should be updated with minimal error and bounds checking later */

typedef struct{
  char *data;
  size_t count;
} string_view;

string_view sv_from_parts(const char *data, size_t count) {
  string_view sv;
  sv.count = count;
  sv.data = data;
  return sv;
}

string_view sv_chop_by_delim(string_view *sv, char delim) {
  size_t i = 0;
  while (i < sv->count && sv->data[i] != delim) {
    i += 1;
  }

  string_view result = sv_from_parts(sv->data, i);

  if (i < sv->count) {
    sv->count -= i + 1;
    sv->data += i + 1;
  } else {
    sv->count -= i;
    sv->data += i;
  }
  return result;
}

/* end of request parser */


int ret = 0;
int enabled = true;

typedef struct{
  char* method;
  char* url;
  char* version;
} http_req_line;

typedef enum {
  HTTP_RES_OK,
  HTTP_RES_INTERNAL_SERVER_ERR, 
} http_status;
  


http_status parse_req_line(http_req_line* req_line, const char* buffer, size_t len) {
  if (!buffer || !req_line) {
    return HTTP_RES_INTERNAL_SERVER_ERR;
  }
  req_line->method = "GET";
  req_line->version = "HTTP/1.0";
  return HTTP_RES_OK;
}

int main(void) {

  char buffer [BUFFER_SIZE];
  char resp[] = "HTTP/1.0 200 OK\r\n"
                "Server: webserver-c\r\nn"
                "Content-type: text/html\r\n\r\n"
                "<html>hello, world</html>\r\n";

  int sockfd = socket(AF_INET, SOCK_STREAM, 0);
  if (sockfd == -1) {
    perror("Webserver (socket)");
    return 1;
  }
  printf("\nSocket created successfully\n");

  //This creates address to bind the socket to 
  struct sockaddr_in host_addr;
  int host_addrlen = sizeof(host_addr);

  host_addr.sin_family = AF_INET;
  host_addr.sin_port = htons(PORT);
  host_addr.sin_addr.s_addr = htonl(INADDR_ANY);


  setsockopt(sockfd, SOL_SOCKET, SO_REUSEADDR, &enabled, sizeof(enabled));

  //This binds the socket to the address
  if (bind(sockfd, (struct sockaddr *)&host_addr, host_addrlen) != 0) {
    perror("Webserver (bind)");
    ret = 1;
    goto exit;

  }
  printf("socket successfuly bound to address\n");

  //listen for incoming connections
  if (listen(sockfd, SOMAXCONN) != 0) {
    perror("webserver (listen)");
    ret = 1;
    goto exit;

  }
  printf("server listening for connections\n");

  //accept incoming connection
  for (;;){
    int newsockfd = accept(sockfd, (struct sockaddr *)&host_addr, (socklen_t *)&host_addrlen); 
    if (newsockfd < 0) {
      perror("webserver (accept)");
      continue;
    }
    printf("Connection accepted\n");

    //read from the socket
    int valread = read(newsockfd, buffer, BUFFER_SIZE);
    if (valread < 0) {
      perror("webserver (read)");
      continue;
    }
    //print socket 
    printf("\n-----\n");
    printf("%s", buffer);
    printf("\n-----\n");

    //write to the socket
    int valwrite = write(newsockfd, resp, strlen(resp));
    if (valwrite < 0) {
      perror("webserver (write)");
      continue;
    }
    close(newsockfd);
  }
  exit:
    close(sockfd);
    return ret;

  return 0;
}

