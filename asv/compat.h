/*
 * compat.h - what Dropbear expects of a libc newer than SVR4.0's (AMIX and
 * Atari System V): types and prototypes the headers lack, and the
 * getaddrinfo family over Manx's resolver (compat.c). IPv4 only.
 * (From asv-ircii's.)
 */
#ifndef ASV_COMPAT_H
#define ASV_COMPAT_H

#include <sys/types.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <stdint.h>

/* POSIX types SVR4.0 predates */
typedef int ssize_t;
typedef long suseconds_t;
struct timespec {
	time_t	tv_sec;
	long	tv_nsec;
};
#ifndef UINT32_MAX
#define UINT32_MAX	0xffffffffU
#endif
#ifndef UINT64_MAX
#define UINT64_MAX	0xffffffffffffffffULL
#endif

/* AMIX's headers define the socket structures and constants but declare
 * none of the functions (libsocket.a has them) */
int socket(int, int, int);
int connect(int, const struct sockaddr *, int);
int bind(int, const struct sockaddr *, int);
int listen(int, int);
int accept(int, struct sockaddr *, int *);
int getpeername(int, struct sockaddr *, int *);
int getsockname(int, struct sockaddr *, int *);
int setsockopt(int, int, int, const void *, int);
int getsockopt(int, int, int, void *, int *);
int send(int, const void *, int, int);
int recv(int, void *, int, int);
int sendto(int, const void *, int, int, const struct sockaddr *, int);
int recvfrom(int, void *, int, int, struct sockaddr *, int *);
int shutdown(int, int);
int gettimeofday(struct timeval *, void *);
int gethostname(char *, int);

/* in libc but undeclared, or missing (compat.c) */
struct rlimit;
int getrlimit(int, struct rlimit *);
int setrlimit(int, const struct rlimit *);
int grantpt(int);
int unlockpt(int);
char *ptsname(int);
int seteuid(uid_t);
int setegid(gid_t);
#include <stddef.h>
int strcasecmp(const char *, const char *);
int strncasecmp(const char *, const char *, size_t);
int nanosleep(const struct timespec *, struct timespec *);
#include <stdarg.h>
int vasprintf(char **, const char *, va_list);
int vsnprintf(char *, size_t, const char *, va_list);
int utimes(const char *, const struct timeval *);
void openlog(const char *, int, int);
void syslog(int, const char *, ...);
void closelog(void);
#include <fcntl.h>
#define SHUT_RD		0	/* shutdown()'s how, as BSD numbers it */
#define SHUT_WR		1
#define SHUT_RDWR	2
#define UIO_MAXIOV	16	/* SVR4's writev limit */
#ifndef O_NOFOLLOW
#define O_NOFOLLOW	0	/* (SVR4.0 has none) */
#endif
#include <sys/uio.h>
#include <sys/select.h>
#include <sys/stat.h>
int select(int, fd_set *, fd_set *, fd_set *, struct timeval *);
int fchmod(int, mode_t);
int writev(int, const struct iovec *, int);
int killpg(int pgrp, int sig);
long random(void);
void srandom(unsigned seed);

struct addrinfo {
	int	ai_flags;
	int	ai_family;
	int	ai_socktype;
	int	ai_protocol;
	int	ai_addrlen;
	char	*ai_canonname;
	struct sockaddr	*ai_addr;
	struct addrinfo	*ai_next;
};

#define AI_PASSIVE	0x01
#define AI_CANONNAME	0x02
#define AI_NUMERICHOST	0x04

#define NI_NUMERICHOST	0x01
#define NI_NUMERICSERV	0x02
#define NI_NAMEREQD	0x04
#define NI_MAXHOST	1025
#define NI_MAXSERV	32

#define EAI_NONAME	1	/* the host is not known */
#define EAI_SERVICE	2	/* the service is not known */
#define EAI_FAMILY	3
#define EAI_MEMORY	4
#define EAI_FAIL	5	/* the name servers failed */

int getaddrinfo(const char *host, const char *service,
	const struct addrinfo *hints, struct addrinfo **res);
void freeaddrinfo(struct addrinfo *ai);
const char *gai_strerror(int err);
int getnameinfo(const struct sockaddr *sa, int salen, char *host, int hostlen,
	char *serv, int servlen, int flags);

#endif /* ASV_COMPAT_H */
