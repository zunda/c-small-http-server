#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <ctype.h>

#define PORT 8080

#define RES_HEADER "HTTP/1.1 200 OK\r\nContent-Type: text/plain\r\nContent-Length: %lu\r\n\r\n"

void
worker_process(int client_socket, struct sockaddr_in *client_addr_p)
{
	union {
		uint32_t hl;
		uint8_t byte[4];
	} client_addr_s;

	char header[BUFSIZ];
	client_addr_s.hl = ntohl(client_addr_p->sin_addr.s_addr);
	snprintf(
		header,
		sizeof(header),
		"%u.%u.%u.%u (%u)",
		client_addr_s.byte[3],
		client_addr_s.byte[2],
		client_addr_s.byte[1],
		client_addr_s.byte[0],
		ntohs(client_addr_p->sin_port)
	);
	printf("%s: accepted connection\n", header);

	char buf[BUFSIZ];
	ssize_t n_read, n_write;
	char res_body[BUFSIZ], res_header[BUFSIZ];
	size_t n_res_body;

	while (1) {
		n_res_body = 0;

		int lf_count = 0;
		int read_error = 0;
		do {
			n_read = read(client_socket, buf, sizeof(buf));
			if (n_read == 0) {
				fprintf(stdout, "%s: disconnected\n", header);
				read_error = 0;
				break;
			} else if (n_read == -1) {
				fprintf(stdout, "%s: read(): %s\n", header, strerror(errno));
				read_error = 0;
				break;
			}
			for (
				ssize_t i = 0;
				i < n_read && n_res_body < sizeof(res_body) - 1;
				i++
			) {
				switch(buf[i]) {
				case '\n':
					lf_count++;
					break;
				case '\r':
					break;
				default:
					lf_count = 0;
					break;
				}
				if (isprint(buf[i])) {
					res_body[n_res_body] = buf[i];
					n_res_body++;
				} else {
					n_res_body += snprintf(
						res_body + n_res_body,
						sizeof(res_body) - n_res_body - 4 - 1,
						"\\x%02X",
						(unsigned char) (buf[i])
					);
					if (buf[i] == '\n' && n_res_body < sizeof(res_body) - 1) {
						res_body[n_res_body] = buf[i];
						n_res_body++;
					}
				}
			}
		} while (lf_count < 2);
		if (read_error) {
			break;
		}
		res_body[n_res_body] = '\0';

		fprintf(stdout, "%s: responding\n", header);
		n_write = write(
			client_socket,
			res_header,
			snprintf(res_header, sizeof(res_header), RES_HEADER, n_res_body)
		);
		if (n_write == -1) {
			fprintf(stdout, "%s: write(): %s\n", header, strerror(errno));
			break;
		}
		n_write = write(client_socket, res_body, n_res_body);
		if (n_write == -1) {
			fprintf(stdout, "%s: write(): %s\n", header, strerror(errno));
			break;
		}
	}
	exit(0);
}

int
main(void)
{
	int server_socket;
	server_socket = socket(AF_INET, SOCK_STREAM, 0);
	if (server_socket == -1) {
		perror("socket()");
		return 1;
	}

	int server_port = PORT;
	if (getenv("PORT")) {
		server_port = atoi(getenv("PORT"));
	}
	struct sockaddr_in server_addr;
	bzero(&server_addr, sizeof(server_addr));
	server_addr.sin_family = AF_INET;
	server_addr.sin_addr.s_addr = htonl(INADDR_ANY);
	server_addr.sin_port = htons(server_port);
	if (
		bind(
			server_socket,
			(struct sockaddr *) &server_addr,
			sizeof(server_addr)
		) < 0
	) {
		perror("bind()");
		return 1;
	}

	if (listen(server_socket, 1) < 0) {
		perror("listen()");
		return 1;
	}
	printf(
		"Server is listening at port %d. Ctrl-C to terminate.\n",
		server_port
	);

	int client_socket;
	struct sockaddr_in client_addr;
	socklen_t client_addr_len = (socklen_t) sizeof(client_addr);
	while (1) {
		client_socket = accept(
			server_socket,
			(struct sockaddr *) &client_addr,
			&client_addr_len
		);
		if (client_socket == -1) {
			perror("accept()");
			continue;
		}

		if (fork() == 0) {
			worker_process(client_socket, &client_addr);
		}
	}

	return 0;
}
