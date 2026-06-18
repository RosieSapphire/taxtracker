/*
 * TODO: I just finished all the major functionality short of actually
 *       implementing the tax calculating algorythm (whatever the fuck that
 *       will be). All I need to do now is, well, that, but also the writing
 *       and reading to and from a file. DO THAT TOMORROW OR SOMETHING!
 *
 * TODO: Add a "magic number" at the beginning of each file to prevent
 *       accidental reading of improper data. Also just don't accept the file
 *       whatsoever if it doesn't end with ".tax".
 *
 * TODO: Implement flags:
 *  -l FILE       List contents of a ".tax" file.
 *  -a            Set program to add mode.
 *  -r            Set program to remove mode.
 *  -o FILE       Specify output file.
 *  -h            Show this help message.
 */

/* Verify precompiler flag sanity. */
#ifdef NDEBUG
        #ifdef DEBUG
                #error "DEBUG cannot be defined when NDEBUG is."
        #endif /* #ifdef DEBUG */
#else          /* #ifdef NDEBUG */
        #ifndef DEBUG
                #error "DEBUG must be defined if NDEBUG is not."
        #endif /* #ifndef DEBUG */
#endif         /* #ifdef NDEBUG #else */

#define _POSIX_C_SOURCE 200809L

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdarg.h>
#include <string.h>

/* FIXME: Actually fucking use these! */
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-macros"

#define MONTH_ISNT    (-2)
#define MONTH_INVALID (-1)
#define MONTH_JAN     (0)
#define MONTH_FEB     (1)
#define MONTH_MAR     (2)
#define MONTH_APR     (3)
#define MONTH_MAY     (4)
#define MONTH_JUN     (5)
#define MONTH_JUL     (6)
#define MONTH_AUG     (7)
#define MONTH_SEP     (8)
#define MONTH_OCT     (9)
#define MONTH_NOV     (10)
#define MONTH_DEC     (11)
#define MONTH_CNT     (12)

#define XACTION_IN  (0u)
#define XACTION_OUT (1u)

#define ARG_LEN_MAX (4096u)
#define ARGS_MAX    (64u)

#define FLAGS_MAX (64u)

#define ARG_INVALID  (-1)
#define ARG_FLAG     (0)
#define ARG_PATH     (1)
#define ARG_YEAR     (2)
#define ARG_MONTH    (3)
#define ARG_DAY      (4)
#define ARG_IO       (5)
#define ARG_PRICE    (6)
#define ARG_USE      (7)
#define ARG_TYPE_CNT (8)

#pragma clang diagnostic pop

#ifdef DEBUG
        #define debugf(...) printf(__VA_ARGS__)
#else /* #ifdef DEBUG */
        #define debugf(...) ((void)0)
#endif /* #ifdef DEBUG #else */

enum flag {
        FLAG_INVALID = -1,
        FLAG_HELP,
        FLAG_FILE,
        FLAG_LIST,
        FLAG_ADD,
        FLAG_REMOVE,
        FLAG_CNT,
};

struct arg {
        union {
                enum flag   flag;
                const char *use;
                const char *path;
                uint64_t    generic;
                uint64_t    price; /* wishful thinking, amirite? lmfao */
                uint16_t    year;
                uint8_t     month;
                uint8_t     day;
                bool        in;
        } v;

        uint32_t _pad0;
        uint16_t _pad1;
        uint8_t  _pad2;
        int8_t   t;
};

struct date {
        uint16_t year;
        uint8_t  month;
        uint8_t  day;
};

struct xaction {
        struct date date;
        uint8_t     type;
};

struct taxes {
        uint64_t        xaction_cnt;
        struct xaction *xactions;
};

static void __attribute__((noreturn)) errorf(const char *const restrict prog,
                                             const char *const restrict fmt,
                                             ...)
{
        va_list args;

        assert(prog);
        assert(fmt);

        va_start(args, fmt);
        fprintf(stderr, "%s: error: ", prog);
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wformat-nonliteral"
        vfprintf(stderr, fmt, args);
#pragma clang diagnostic pop
        va_end(args);

        exit(EXIT_FAILURE);
}

static enum flag flag_parse(const char *const restrict flag)
{
        const char fc = flag[1];

        assert(flag);

        /*
         * Redundant, since `arg_is_flag()` should've taken care of this
         * already, but I am of the belief that it's better safe than sorry.
         */
        assert(strnlen(flag, 4u) == 2u);
        assert(flag[2] == '\0');

        /* 
         * CAUTION: This _does_ mean that only lowercase flags are acceptable,
         *          which is fine for now, but if I decide I want capital
         *          letter flags later, this will mark them as invalid.
         */
        assert(fc >= 'a' && fc <= 'z');

        switch (fc) {
        default:
                return FLAG_INVALID;

        case 'l':
                return FLAG_LIST;

        case 'a':
                return FLAG_ADD;

        case 'r':
                return FLAG_REMOVE;

        case 'h':
                return FLAG_HELP;

        case 'f':
                return FLAG_FILE;
        }
}

static const char *arg_type_str(const int8_t t)
{
        switch (t) {
        default:
                return "<UNKNOWN_INVALID>";

        case ARG_INVALID:
                return "<KNOWN_INVALID>";

        case ARG_FLAG:
                return "flag";

        case ARG_PATH:
                return "path";

        case ARG_YEAR:
                return "year";

        case ARG_MONTH:
                return "month";

        case ARG_DAY:
                return "day";

        case ARG_IO:
                return "io";

        case ARG_PRICE:
                return "price";

        case ARG_USE:
                return "use";
        }
}

static size_t arg_str_len(const char *const s)
{
        size_t l;

        assert(s);
        l = strnlen(s, ARG_LEN_MAX);
        assert(l);

        return l;
}

static bool str_is_num(const char *const s, const bool inc_dec)
{
        const size_t l = arg_str_len(s);

        for (size_t i = 0ul; i < l; ++i) {
                if (s[i] >= '0' && s[i] <= '9')
                        continue;

                if (s[i] == '.' && inc_dec)
                        continue;

                return false;
        }

        return true;
}

static bool arg_is_flag(const char *const a)
{
        const size_t l = arg_str_len(a);

        if (l > 2)
                return false;

        if (a[0] != '-')
                return false;

        if (a[1] < 'a' || a[1] > 'z')
                return false;

        return true;
}

static bool arg_is_year(const char *const a)
{
        const size_t l = arg_str_len(a);

        if (!str_is_num(a, false))
                return false;

        /*
         * BUG: This function will break after the year 9999.
         *
         * But that's fine, because what fucking psychopath would preserve
         * this code long enough for that to even become a problem? Like
         * seriously, sorry to get existential here, but I will have already
         * been LONG dead for almost 8000 years by that point. My disheveled
         * remains wouldn't even be a distant memory in any living creature's
         * consciousness since every one and every thing that once knew me, or
         * could even have hoped to know me by then would also be long dead. 
         *
         * The only living memory that this program could ever have is if my
         * hard drive were to have been preserved this entire time only for
         * somebody to have found this codebase in pristine condition. That's
         * assuming they would even know what to look for and not accounting
         * for why somebody that far into the future would be looking at MY
         * hard drive out of all things given the fucking eons that have
         * passed- AGAIN, assuming it still even exists by that point
         * (which, ONCE AGAIN, WHY WOULD IT?!)!
         *
         * As of writing this, it is 2026, meaning that this specific function
         * work still be working for another good 7974 years. That's assuming
         * it doesn't get swept under the rug and forgotten like many other
         * projects or both mine and many others have. Hell, that's assuming
         * this code even gets posted to GitHub or something in order for it
         * to even be ABLE to be archived short of being found on one of my
         * drives in some kind of wreckage.
         *
         * Assuming any of the above outlandish circumstances are even
         * REMOTELY possible by that point and taxes and/or the U.S.
         * government are even so much as a distant memory, I would like to
         * take this moment to appreciate the multi-generational gap that has
         * occured between now and then.
         *
         * So hey, Mr. or Mrs. archiver dude/gal. I would fucking LOVE to know
         * how in God AND Satan's name you managed to be in a position to read
         * this code in any capacity, but I know there's no way you could even
         * come close to telling me, provided my soul even still exists by
         * the point you're at in history.
         */
        if (l != 4ul)
                return false;

        return true;
}

static bool arg_is_day(const char *const a)
{
        const size_t l = arg_str_len(a);

        if (!str_is_num(a, false) || l > 2ul)
                return false;

        return true;
}

static bool arg_is_path(const char *const a)
{
        enum {
                EXT_LEN = 4ul
        };

        const char  *e;
        const size_t l = arg_str_len(a);

        if (l < (EXT_LEN + 1ul))
                return false;

        e = &a[l - EXT_LEN];

        return (e[0] == '.' && e[1] == 't' && e[2] == 'a' && e[3] == 'x');
}

static bool arg_is_io(const char *const a)
{
        const char  *cmp[2] = { "in", "out" };
        const size_t l      = arg_str_len(a);
        size_t       d;

        if (l < 2ul || l > 3ul)
                return false;

        d = l - 2ul;

        for (size_t i = 0ul; i < l; ++i)
                if (cmp[d][i] != a[i])
                        return false;

        return true;
}

#define PRICE_ISNT    (0xFFFFFFFFFFFFFFFEul)
#define PRICE_INVALID (0xFFFFFFFFFFFFFFFFul)

static uint64_t arg_price_get(const char *const a)
{
        enum {
                DOLLAR_SZ = 18u,
                PENNY_SZ  = 2u,
                PRICE_SZ  = DOLLAR_SZ + PENNY_SZ + 1u,
        };

        const size_t l = arg_str_len(a);
        size_t       d;
        uint64_t     dol, cen;
        char         tmp[DOLLAR_SZ];

        /* This is assuming a minimum of `$0.01`. */
        if (l < 4ul)
                return PRICE_ISNT;

        if (!str_is_num(a, true))
                return PRICE_ISNT;

        /* This WILL overflow the 64-bit integer. */
        /*
         * FIXME: This isn't even the right fix, I don't think, since it gets
         *        divided by 100 or something, but I am not fucking sure right
         *        now, so I wanna make sure it gets fixed at some point.
         */
        assert(l <= PRICE_SZ);

        /* Make 100% sure the 3rd-to-last character is a decimal point. */
        d = l - 3ul;
        if (a[d] != '.')
                return PRICE_INVALID;

        (void)memcpy(tmp, a, l);

        tmp[d] = '\0';
        dol    = (uint64_t)atol(tmp);
        cen    = (uint64_t)atol(tmp + d + 1ul);

        return (dol * 100) + cen;
}

static int arg_month_get(const char *const s)
{
        enum {
                MON_LEN = 3ul
        };

        char a, b, c;

        a = s[0];
        b = s[1];
        c = s[2];

        if (arg_str_len(s) != MON_LEN)
                return MONTH_ISNT;

        /* January, June and July. */
        if (a == 'J') {
                if (b == 'a') {
                        if (c == 'n')
                                return MONTH_JAN;
                } else if (b == 'u') {
                        if (c == 'n')
                                return MONTH_JUN;
                        else if (c == 'l')
                                return MONTH_JUL;
                } else {
                        return MONTH_INVALID;
                }
                /* February. */
        } else if (a == 'F') {
                if (b == 'e')
                        if (c == 'b')
                                return MONTH_FEB;
                        else
                                return MONTH_INVALID;
                else
                        return MONTH_INVALID;
                /* March and May. */
        } else if (a == 'M') {
                if (b == 'a') {
                        if (c == 'r')
                                return MONTH_MAR;
                        else if (c == 'y')
                                return MONTH_MAY;
                        else
                                return MONTH_INVALID;
                } else {
                        return MONTH_INVALID;
                }
                /* April and August. */
        } else if (a == 'A') {
                if (b == 'p')
                        if (c == 'r')
                                return MONTH_APR;
                        else
                                return MONTH_INVALID;
                else if (b == 'u')
                        if (c == 'g')
                                return MONTH_AUG;
                        else
                                return MONTH_INVALID;
                else
                        return MONTH_INVALID;
                /* September. */
        } else if (a == 'S') {
                if (b == 'e')
                        if (c == 'p')
                                return MONTH_SEP;
                        else
                                return MONTH_INVALID;
                else
                        return MONTH_INVALID;
                /* October. */
        } else if (a == 'O') {
                if (b == 'c')
                        if (c == 't')
                                return MONTH_OCT;
                        else
                                return MONTH_INVALID;
                else
                        return MONTH_INVALID;
                /* November */
        } else if (a == 'N') {
                if (b == 'o')
                        if (c == 'v')
                                return MONTH_NOV;
                        else
                                return MONTH_INVALID;
                else
                        return MONTH_INVALID;
                /* December. */
        } else if (a == 'D') {
                if (b == 'e')
                        if (c == 'c')
                                return MONTH_DEC;
                        else
                                return MONTH_INVALID;
                else
                        return MONTH_INVALID;
        } else {
                return MONTH_INVALID;
        }

        return MONTH_INVALID;
}

static int args_parse(struct arg *const restrict out,
                      const int ac,
                      const char *const *const restrict av)
{
        const char *prog;
        int         cnt = 0;

        assert(ac > 0);
        assert((unsigned int)ac < FLAGS_MAX);
        assert(av);

        prog = av[0];
        assert(prog);

        /*
         * FIXME: This is beligerently frail.
         */
        for (int i = 1; i < ac; ++i) {
                const char *const s = av[i];
                uint64_t          price;
                int               mon_i;

                if (arg_is_flag(s)) {
                        const enum flag f = flag_parse(s);

                        if (f == FLAG_INVALID) {
                                errorf(prog,
                                       "argument %d has invalid flag \"%s\".\n",
                                       i,
                                       s);
                        }

                        out[cnt].v.flag = f;
                        out[cnt].t      = ARG_FLAG;
                } else if (arg_is_path(s)) {
                        out[cnt].v.path = s;
                        out[cnt].t      = ARG_PATH;
                } else if (arg_is_year(s)) {
                        const int num = atoi(s);

                        /* Redundant but idgaf. */
                        assert(num > 0);
                        assert(num < 10000);

                        out[cnt].v.year = (uint16_t)num;
                        out[cnt].t      = ARG_YEAR;
                } else if ((mon_i = arg_month_get(s)) != MONTH_ISNT) {
                        if (mon_i < 0) {
                                errorf(prog,
                                       "invalid month from 3-"
                                       "char string \"%s\".\n",
                                       s);
                        }
                        assert(mon_i < MONTH_CNT);
                        out[cnt].v.month = (uint8_t)mon_i;
                        out[cnt].t       = ARG_MONTH;
                } else if (arg_is_day(s)) {
                        const int num = atoi(s);

                        if (num <= 0) {
                                errorf(prog,
                                       "there is no day %d of any mon_i.\n",
                                       num);
                        }

                        /*
                         * FIXME: This doesn't count for months that only have
                         *        30 or 28 days, but I don't really fucking
                         *        care. 100% of the time I'm checking this
                         *        shit, I have the date right next to me, so
                         *        I'm not gonna get it wrong. lmfao
                         */
                        if (num > 31) {
                                errorf(prog,
                                       "there are no months with more "
                                       "than 31 days; you put %d.\n",
                                       num);
                        }

                        out[cnt].v.day = (uint8_t)num;
                        out[cnt].t     = ARG_DAY;
                } else if (arg_is_io(s)) {
                        /* pedantic paranoid check! */
                        assert(!strncmp(s, "in", 3u) ||
                               !strncmp(s, "out", 4u));

                        out[cnt].v.in = (s[0] == 'i');
                        out[cnt].t    = ARG_IO;
                } else if ((price = arg_price_get(s)) != PRICE_ISNT) {
                        if (price == PRICE_INVALID) {
                                errorf(prog,
                                       "price string %s is invalid.\n",
                                       s);
                        }

                        assert(price > 0ul);

                        out[cnt].v.in = (s[0] == 'i');
                        out[cnt].t    = ARG_PRICE;
                } else {
                        /* Assume it's a use string if all else fails. */
                        out[cnt].v.use = s;
                        out[cnt].t     = ARG_USE;
                }

                debugf("Argument %d \"%s\" is a %s.\n",
                       cnt + 1,
                       s,
                       arg_type_str(out[cnt].t));

                ++cnt;
        }

        return cnt;
}

static inline bool args_has_help_flag(const struct arg *const arr,
                                      const int               cnt)
{
        for (int i = 0; i < cnt; ++i) {
                if (arr[i].t != ARG_FLAG)
                        continue;

                if (arr[i].v.flag == FLAG_HELP)
                        return true;
        }

        return false;
}

static void print_help(const char *const prog)
{
        printf("Usage:\n");
        printf("  %s -f FILE -l\n", prog);
        printf("  %s -f FILE -a Y M D IO QTY USE\n", prog);
        printf("  %s -f FILE -r INDEX\n", prog);
        printf("  %s -h\n", prog);
        printf("\n");
        printf("Options\n");
        printf("  -f FILE                    Use FILE as tax file.\n");
        printf("  -a Y M D IO QTY USE        Add entry to FILE.\n");
        printf("  -r INDEX                   Nuke entry from FILE.\n");
        printf("  -l                         List data in FILE.\n");
        printf("  -h                         Show help message.\n");
        printf("\n");
        printf("Examples:\n");
        printf("  %s -f out.tax -l\n", prog);
        printf("  %s -f out.tax -a 2026 May 23 in 8463.16 \"DistroKid\"\n",
               prog);
        printf("  %s -f out.tax -a 2001 Sep 11 out 653.97 \"Planes\"\n",
               prog);
        printf("  %s -f out.tax -r 46\n", prog);
}

int main(const int argc, const char **argv)
{
        const char *const prog = argv[0];

        struct arg args[ARGS_MAX];
        int        arg_cnt = 0;

        assert(prog);
        debugf("Rosie's Tax Tracker CLI [DEBUG]\n");

        if (argc <= 1)
                errorf(prog, "no arguments supplied (use -h for help).\n");

        arg_cnt = args_parse(args, argc, argv);
        assert(arg_cnt);

        /* Prioritize help flag above all else. */
        if (args_has_help_flag(args, arg_cnt)) {
                print_help(prog);
                exit(EXIT_SUCCESS);
        }

        debugf("NO PROBLEMS!\n");

        exit(EXIT_SUCCESS);
}
