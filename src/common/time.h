#pragma once
#include <stdint.h>

#include <sys/timerfd.h>

static int time_create()
{
    const int fd = timerfd_create(CLOCK_REALTIME, 0);
    struct itimerspec time = { .it_value = { .tv_nsec = 1 } };
    timerfd_settime(fd, 0, &time, 0);
    return fd;
}
static int time_passed(uint32_t now, uint32_t old, uint64_t cnt)
{
    return (now / cnt) != (old / cnt);
}
