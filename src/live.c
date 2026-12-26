#define _POSIX_C_SOURCE 200809L
#define _DEFAULT_SOURCE 1

#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <net/if.h>
#include <linux/can.h>
#include <linux/sockios.h>

#include "live.h"
#include "logio.h"

static volatile sig_atomic_t stopflag;

static void onstop(int sig) {
    (void)sig;
    stopflag = 1;
}

void liveInstallHandlers(void) {
    struct sigaction sa;

    memset(&sa, 0, sizeof sa);
    sa.sa_handler = onstop;
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);
}

int liveInterrupted(void) {
    return stopflag != 0;
}

int liveOpen(const char *iface) {
    struct sockaddr_can addr;
    struct ifreq ifr;
    size_t len;
    int fd = socket(PF_CAN, SOCK_RAW, CAN_RAW);

    if (fd < 0) {
        return -1;
    }
    memset(&ifr, 0, sizeof ifr);
    len = strlen(iface);
    if (len == 0u || len >= IFNAMSIZ) {
        close(fd);
        return -1;
    }
    memcpy(ifr.ifr_name, iface, len + 1u);
    if (ioctl(fd, SIOCGIFINDEX, &ifr) < 0) {
        close(fd);
        return -1;
    }
    memset(&addr, 0, sizeof addr);
    addr.can_family = AF_CAN;
    addr.can_ifindex = ifr.ifr_ifindex;
    if (bind(fd, (struct sockaddr *)&addr, sizeof addr) < 0) {
        close(fd);
        return -1;
    }
    return fd;
}

void liveClose(int fd) {
    if (fd >= 0) {
        close(fd);
    }
}

static int toKernel(const struct CanFrame *frame, struct can_frame *cf) {
    memset(cf, 0, sizeof *cf);
    if (frame->dlc > 8u) {
        return -1;
    }
    if (frame->id > (frame->extended ? IDEFFMAX : IDSTDMAX)) {
        return -1;
    }
    cf->can_id = frame->id;
    if (frame->extended) {
        cf->can_id |= CAN_EFF_FLAG;
    }
    if (frame->rtr) {
        cf->can_id |= CAN_RTR_FLAG;
    }
    cf->can_dlc = frame->dlc;
    memcpy(cf->data, frame->data, sizeof cf->data);
    return 0;
}

static void fromKernel(const struct can_frame *cf, struct CanFrame *frame) {
    memset(frame, 0, sizeof *frame);
    frame->extended = (cf->can_id & CAN_EFF_FLAG) ? 1 : 0;
    frame->rtr = (cf->can_id & CAN_RTR_FLAG) ? 1 : 0;
    frame->id = cf->can_id & (frame->extended ? (unsigned long)CAN_EFF_MASK
                                              : (unsigned long)CAN_SFF_MASK);
    frame->dlc = cf->can_dlc > 8u ? 8u : cf->can_dlc;
    memcpy(frame->data, cf->data, sizeof frame->data);
}

int liveSend(int fd, const struct CanFrame *frame) {
    struct can_frame cf;
    ssize_t n;

    if (toKernel(frame, &cf) != 0) {
        return -1;
    }
    n = write(fd, &cf, sizeof cf);
    if (n < 0 || (size_t)n != sizeof cf) {
        return -1;
    }
    return 0;
}

static double stampFor(int fd) {
    struct timespec ts;

    if (ioctl(fd, SIOCGSTAMPNS, &ts) == 0) {
        return (double)ts.tv_sec + (double)ts.tv_nsec / 1e9;
    }
    clock_gettime(CLOCK_REALTIME, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec / 1e9;
}

long liveSniff(int fd, const struct SniffOpts *opts) {
    long handled = 0;

    for (;;) {
        struct can_frame cf;
        struct CanFrame frame;
        struct LogEntry entry;
        FILE *out = opts->out != NULL ? opts->out : stdout;
        ssize_t n;

        if (liveInterrupted()) {
            break;
        }
        if (opts->count >= 0 && handled >= opts->count) {
            break;
        }
        n = read(fd, &cf, sizeof cf);
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            return -1;
        }
        if ((size_t)n != sizeof cf) {
            continue;
        }
        fromKernel(&cf, &frame);
        if (opts->mask != 0u
            && !frameMatches(&frame, (unsigned)opts->filter, (unsigned)opts->mask)) {
            continue;
        }
        entry.stamp = stampFor(fd);
        snprintf(entry.iface, sizeof entry.iface, "%s",
                 opts->iface != NULL ? opts->iface : "can0");
        entry.frame = frame;
        if (!opts->quiet) {
            if (opts->format == SNIFFLOG) {
                writeLogLine(out, &entry);
            } else if (opts->format == SNIFFJSON) {
                printFrameJson(&frame, out);
            } else {
                char text[FRAMETEXTMAX];
                if (formatFrame(&frame, text) == 0) {
                    fprintf(out, "%s %s\n", entry.iface, text);
                }
            }
            fflush(out);
        }
        handled++;
    }
    return handled;
}
