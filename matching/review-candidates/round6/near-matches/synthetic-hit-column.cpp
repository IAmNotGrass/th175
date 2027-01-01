// Independent ordinary rectangle column conversion and grid sampling.
#include <cassert>
#include <cmath>
#include <initializer_list>
#include <cstring>
#include <emmintrin.h>
int main() {
    unsigned count=0;
    for (int j=-4096;j<=4096;++j) {
        float packed=_mm_cvtss_f32(_mm_cvtepi32_ps(_mm_cvtsi32_si128(j)));
        float natural=float(j);
        assert(std::memcmp(&packed,&natural,sizeof(float))==0);
        for(float radius:{8.f,16.f,32.f,64.f}) {
            const double p=std::floor(double(packed*3.f/radius));
            const double n=std::floor(double(natural*3.f/radius));
            assert(p==n);
            ++count;
        }
    }
    return count==32772?0:1;
}
