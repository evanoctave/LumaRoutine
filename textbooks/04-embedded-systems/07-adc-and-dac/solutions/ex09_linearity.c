/* Exercise 9: endpoint DNL and INL of a 3-bit converter. */
#include <stdio.h>

#define N_EDGES 7

int main(void)
{
    const double edge[N_EDGES] = {0.7, 1.6, 3.0, 3.0, 4.6, 5.5, 7.0};
    double width = (edge[N_EDGES - 1] - edge[0]) / (N_EDGES - 1);

    printf("offset %+.3f LSB, gain %+.3f LSB, mean code width %.3f LSB\n",
           edge[0] - 0.5, (edge[N_EDGES - 1] - edge[0]) - 6.0, width);
    printf("code  width     DNL   INL at upper edge\n");
    for (int k = 1; k < N_EDGES; k++) {
        double w = edge[k] - edge[k - 1];
        double inl = (edge[k] - (edge[0] + k * width)) / width;
        printf("%4d  %5.2f  %+6.3f  %+6.3f%s\n", k, w, w / width - 1.0, inl,
               w <= 0.0 ? "  missing code" : "");
    }
    return 0;
}
