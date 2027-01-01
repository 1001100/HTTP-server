#include <arpa/inet.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <sys/socket.h>
#include <unistd.h>
#include <ctype.h>
#include <stdbool.h>


#define PORT 7999
#define BUFFER_SIZE 1024


/* minimal http/1.1 request parser *HELPER FUNCTIONS/STRUCTS* using common string_view implementation. Should move this to new helper soon */

typedef struct{
  const char *data;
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

string_view sv_trim_right(string_view sv){
  size_t i = 0;

  while (i < sv.count && isspace(sv.data[sv.count - 1 - i])) {
    i += 1;
  }
  return sv_from_parts(sv.data, sv.count - i);
}

bool sv_equal(string_view a, string_view b){
  if (a.count != b.count){
    return false;

  } else {
    return memcmp(a.data, b.data, a.count) == 0;
  }
}


typedef struct{
  string_view method;
  string_view url;
  string_view version;
} http_req_line;

typedef struct {
  string_view name;
  string_view value;
} header;

//add connection struct later here


/* end of request parser */

/* Initializing data for stalled or timeout connections*/ 

const int sec = 10;
const int microsec = 0;
struct timeval tv = {.tv_sec = sec, .tv_usec = microsec};

/* End*/ 


/* Error and status functions */

  // parse result errors for parsing buffer into request line, and further into method, url, version
typedef enum {
  PARSE_OK,
  PARSE_INCOMPLETE, //ok so far, but need more bytes
  PARSE_BAD,        //malformed
  PARSE_TOO_LARGE,
  PARSE_UNSUPPORTED,
} parse_result;

  //http_status used for after parsing data. This is a response to the request itself.
typedef enum {
  HTTP_200_OK                  =200,
  HTTP_400_BAD_REQUEST         =400, 
  HTTP_404_NOT_FOUND           =404, 
  HTTP_431_TOO_LARGE           =431,
  HTTP_500_INTERNAL            =500,
  HTTP_505_VERSION_UNSUPPORTED =505,
} http_status;

/* End error and status functions */

  //prototypes
parse_result parse_req_line(string_view raw, http_req_line* req);


int main(void) {
  
  int ret = 0;
  int enabled = true;

  char resp[] = "HTTP/1.0 200 OK\r\n"
                "Server: webserver-c\r\nn"
                "Content-type: text/html\r\n\r\n"
                "<html>hello mouse, i hope you feel better</html>\r\n";

    //This creates new socket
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


    /* Socket options*/

    // reuse socket address
  setsockopt(sockfd, SOL_SOCKET, SO_REUSEADDR, &enabled, sizeof(enabled));

    //set timeout of reading incoming data
  setsockopt(sockfd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));

    /* End socket options*/
    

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
    
    /* 
      New loop starts for one connection, and data for each connection should be maintained within here. 
      - New buffer initialized for each connection
      - Add connection struct to contain all relevant data and implement multithreading later
     */


    char buffer [BUFFER_SIZE];
      
      //accept new incoming connection
    int newsockfd = accept(sockfd, (struct sockaddr *)&host_addr, (socklen_t *)&host_addrlen); 
    if (newsockfd < 0) {
      perror("webserver (accept)");
      continue;
    }
    printf("Connection accepted\n");

      //read from the socket
    ssize_t valread = read(newsockfd, buffer, BUFFER_SIZE);
    if (valread < 0) {
      perror("webserver (read)");
      continue;
    }
    if (valread == 0) {
      continue;
    }
    

      //initialize raw socket data to stringview to parse
    string_view raw = {
      .data = buffer,
      .count = valread,
    };

    http_req_line req = {0};

    parse_result status = parse_req_line(raw, &req);
    
      //write to the socket
    ssize_t valwrite = write(newsockfd, resp, strlen(resp));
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


parse_result parse_req_line(string_view raw, http_req_line* req) {
  /* Parses the request line before headers and allocates to http request line struct */

  string_view line = sv_trim_right(sv_chop_by_delim(&raw, '\n'));

  req->method = sv_chop_by_delim(&line, ' ');
  req->url = sv_chop_by_delim(&line, ' ');
  req->version = line;

  //--Structural--

  //check this first, if request is incomplete it will look the same as a bad request until the rest of the data arrives
  if (raw.count == line.count) {
    if (BUFFER_SIZE == raw.count) 
      return PARSE_TOO_LARGE;
    else
      return PARSE_INCOMPLETE;
  }
  return PARSE_BAD;


  if (req->method.count == 0 || req->url.count == 0 || req->version.count == 0) {
    return PARSE_BAD;
  }

  //--Semantic--
  
  // Parse method

  if (sv_equal(req->method, (string_view){"GET", strlen("GET")}) || (sv_equal(req->method, (string_view){"HEAD", strlen("HEAD")}))){
    return PARSE_OK;

  } else if (sv_equal(req->method, (string_view){"PRI", strlen("PRI")})) {
    return PARSE_UNSUPPORTED;

  } else { 
    return PARSE_BAD;
  
  }
  //Parse document URL

  //Parse version

  if (sv_equal(req->version, (string_view){"HTTP/1.1", strlen("HTTP/1.1")}) || (sv_equal(req->version, (string_view){"HTTP/1.0", strlen("HTTP/1.0")}))){
    return PARSE_OK;

  } else {
    return PARSE_BAD;
  }

  return PARSE_OK;
}


/* 
  Implement translation form parse to http code
  
  How to dynamically parse document URL

  Resolving and returning correct errors

  parsing and resolving header information



  Multithreading
 */ 
