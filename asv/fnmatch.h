/* fnmatch.h - for Dropbear's scp on SVR4.0, which has only libgen's
 * gmatch: *, ? and [...] (with ! or ^ and ranges); no flags (compat.c) */
#ifndef ASV_FNMATCH_H
#define ASV_FNMATCH_H
#define FNM_NOMATCH	1
int fnmatch(const char *pattern, const char *string, int flags);
#endif
