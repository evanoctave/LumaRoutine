/* solutions/ex08/main.c */
#include <stdio.h>

#include "filter.h"
#include "sensor.h"

int main(void)
{
    printf("%d\n", filter_apply(sensor_read()));
    return 0;
}
