/*
 * compat.c - getaddrinfo, freeaddrinfo, gai_strerror and getnameinfo for
 * SVR4.0 (AMIX, Atari System V): a static program there has no resolver
 * (it lives in the shared libnsl only), so names go through Manx's stub
 * resolver, dns_resolve(), which reads /etc/hosts and asks the name
 * servers of /etc/resolv.conf itself. IPv4 only.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <signal.h>
#include "compat.h"
#include "dns.h"

/* SVR4 has process groups but no killpg() */
int killpg(int pgrp, int sig)
{
	return kill(-pgrp, sig);
}

/* BSD random(): 31-bit values from SVR4's 48-bit generator */
long random(void)
{
	return lrand48();
}

void srandom(unsigned seed)
{
	srand48((long)seed);
}

static int service_port(const char *service)
{
	static const struct { const char *name; int port; } known[] = {
		{ "irc", 6667 }, { "ircs", 6697 }, { "ircd", 6667 },
		{ "ident", 113 }, { "auth", 113 }, { "http", 80 }, { "https", 443 },
		{ "telnet", 23 }, { "ftp", 21 }, { "ssh", 22 }, { "icb", 7326 },
	};
	unsigned i;

	if (service == NULL || *service == '\0')
		return 0;
	if (isdigit((unsigned char)*service))
		return atoi(service) & 0xffff;
	for (i = 0; i < sizeof known / sizeof known[0]; i++)
		if (strcmp(known[i].name, service) == 0)
			return known[i].port;
	return -1;
}

int getaddrinfo(const char *host, const char *service,
	const struct addrinfo *hints, struct addrinfo **res)
{
	struct addrinfo *ai;
	struct sockaddr_in *sin;
	unsigned char ip[4];
	int port = service_port(service);
	int socktype = hints ? hints->ai_socktype : 0;
	int flags = hints ? hints->ai_flags : 0;

	*res = NULL;
	if (hints && hints->ai_family != AF_UNSPEC && hints->ai_family != AF_INET)
		return EAI_FAMILY;
	if (port < 0)
		return EAI_SERVICE;
	if (host == NULL || *host == '\0') {
		/* no host: the wildcard for a listener, loopback for a client */
		unsigned long a = (flags & AI_PASSIVE) ? INADDR_ANY : htonl(INADDR_LOOPBACK);

		memcpy(ip, &a, 4);
	} else {
		int rc = dns_resolve(host, ip);

		if (rc != 0)
			return rc == -1 ? EAI_NONAME : EAI_FAIL;
	}
	ai = calloc(1, sizeof *ai + sizeof *sin);
	if (ai == NULL)
		return EAI_MEMORY;
	sin = (struct sockaddr_in *)(ai + 1);
	sin->sin_family = AF_INET;
	sin->sin_port = htons((unsigned short)port);
	memcpy(&sin->sin_addr, ip, 4);
	ai->ai_family = AF_INET;
	ai->ai_socktype = socktype ? socktype : SOCK_STREAM;
	ai->ai_protocol = 0;
	ai->ai_addrlen = sizeof *sin;
	ai->ai_addr = (struct sockaddr *)sin;
	if ((flags & AI_CANONNAME) && host)
		ai->ai_canonname = strdup(host);
	*res = ai;
	return 0;
}

void freeaddrinfo(struct addrinfo *ai)
{
	while (ai) {
		struct addrinfo *next = ai->ai_next;

		free(ai->ai_canonname);
		free(ai);
		ai = next;
	}
}

const char *gai_strerror(int err)
{
	switch (err) {
	case EAI_NONAME: return "host not found";
	case EAI_SERVICE: return "service not known";
	case EAI_FAMILY: return "address family not supported";
	case EAI_MEMORY: return "out of memory";
	case EAI_FAIL: return "name server failure";
	}
	return "name lookup error";
}

/* numeric only: a reverse lookup is not worth a round trip here */
int getnameinfo(const struct sockaddr *sa, int salen, char *host, int hostlen,
	char *serv, int servlen, int flags)
{
	const struct sockaddr_in *sin = (const struct sockaddr_in *)sa;
	const unsigned char *b = (const unsigned char *)&sin->sin_addr;

	if (sa->sa_family != AF_INET)
		return EAI_FAMILY;
	if ((flags & NI_NAMEREQD) && !(flags & NI_NUMERICHOST))
		return EAI_NONAME;
	if (host && hostlen > 0) {
		char buf[16];

		sprintf(buf, "%d.%d.%d.%d", b[0], b[1], b[2], b[3]);
		strncpy(host, buf, hostlen - 1);
		host[hostlen - 1] = '\0';
	}
	if (serv && servlen > 0) {
		char buf[8];

		sprintf(buf, "%d", ntohs(sin->sin_port));
		strncpy(serv, buf, servlen - 1);
		serv[servlen - 1] = '\0';
	}
	return 0;
}

/* --- for Dropbear: what SVR4.0's libc lacks --- */
#include <ctype.h>

int strncasecmp(const char *a, const char *b, size_t n)
{
	int ca, cb;

	for (; n > 0; n--, a++, b++) {
		ca = tolower((unsigned char)*a);
		cb = tolower((unsigned char)*b);
		if (ca != cb || ca == 0)
			return ca - cb;
	}
	return 0;
}

int strcasecmp(const char *a, const char *b)
{
	return strncasecmp(a, b, (size_t)-1);
}

/* select's timeout, to the clock's tick; no remaining time reported */
int nanosleep(const struct timespec *req, struct timespec *rem)
{
	struct timeval tv;

	tv.tv_sec = req->tv_sec;
	tv.tv_usec = req->tv_nsec / 1000;
	if (rem)
		rem->tv_sec = rem->tv_nsec = 0;
	return select(0, NULL, NULL, NULL, &tv);
}

/* scp's pattern check (fnmatch.h): flags are not supported */
int fnmatch(const char *p, const char *s, int flags)
{
	int neg, ok;
	unsigned char lo, hi, c;

	(void)flags;
	for (; *p; p++, s++) {
		switch (*p) {
		case '*':
			while (*p == '*')
				p++;
			if (*p == 0)
				return 0;
			for (; *s; s++)
				if (fnmatch(p, s, 0) == 0)
					return 0;
			return 1;
		case '?':
			if (*s == 0)
				return 1;
			break;
		case '[':
			if (*s == 0)
				return 1;
			c = (unsigned char)*s;
			p++;
			neg = (*p == '!' || *p == '^');
			if (neg)
				p++;
			ok = 0;
			do {
				lo = hi = (unsigned char)*p++;
				if (*p == '-' && p[1] && p[1] != ']') {
					hi = (unsigned char)p[1];
					p += 2;
				}
				if (c >= lo && c <= hi)
					ok = 1;
			} while (*p && *p != ']');
			if (*p == 0 || ok == neg)
				return 1;
			break;
		default:
			if (*p != *s)
				return 1;
		}
	}
	return *s != 0;
}

/* scp's messages */
int vasprintf(char **out, const char *fmt, va_list ap)
{
	va_list aq;
	int n;

	va_copy(aq, ap);
	n = vsnprintf(NULL, 0, fmt, aq);
	va_end(aq);
	if (n < 0 || (*out = malloc(n + 1)) == NULL)
		return -1;
	return vsnprintf(*out, n + 1, fmt, ap);
}

/* scp -p: utime's whole seconds */
#include <utime.h>
int utimes(const char *path, const struct timeval *tv)
{
	struct utimbuf u;

	if (tv == NULL)
		return utime(path, NULL);
	u.actime = tv[0].tv_sec;
	u.modtime = tv[1].tv_sec;
	return utime(path, &u);
}
