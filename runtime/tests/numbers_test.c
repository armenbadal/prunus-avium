#include "test_support.h"

#include "numbers.h"

#include <assert.h>
#include <math.h>

int main(void)
{
    assert(avium_sqr(4.0, 1) == 2.0);
    assert(avium_sqr(0.0, 2) == 0.0);
    assert(isinf(avium_sqr(INFINITY, 3)) && avium_sqr(INFINITY, 3) > 0.0);
    assert(isnan(avium_sqr(NAN, 4)));

    const double negativeZero = avium_sqr(-0.0, 5);
    assert(negativeZero == 0.0);
    assert(signbit(negativeZero));

    return 0;
}
