// Portable CPU state for AVS dynamictexture's fixed 256x256 ripple resource.
#ifndef TH175_PROBE_RIPPLE_HPP
#define TH175_PROBE_RIPPLE_HPP
#include <cstdint>
#include <cstddef>
#include <vector>
namespace probe_ripple {
struct Shared {
    uint32_t seed=1;
    int x=0,y=0; // Native module globals: shared even across different resources.
    uint32_t next(){seed=seed*214013u+2531011u;return (seed>>16)&32767u;}
};
struct State {
    static const int width=256,height=256,count=width*height;
    std::vector<float> buffers[2];
    std::vector<unsigned char> pixels;
    uint32_t ticks=0,phase=0;
    int countdown=0,output=1;
    State():pixels(count,128){buffers[0].resize(count,0);buffers[1].resize(count,0);}
    void step(Shared &shared){
        ++ticks; // Unsigned wrap preserves the native counter's low parity bit.
        if(!(ticks&1)){
            phase^=1;output=(int)phase;
            auto &source=buffers[1-output];auto &target=buffers[output];
            if(--countdown<0){shared.x=(int)(shared.next()%253)+1;shared.y=(int)(shared.next()%253)+1;countdown=2;}
            std::size_t drop=(std::size_t)shared.y*width+shared.x;
            source[drop]=target[drop]=120.0f;
            for(int y=1;y<255;++y)for(int x=1;x<255;++x){int i=y*width+x;
                // Follow the SSE2 binary64 addition order. Volatile temporaries
                // also force binary64 rounding on 32-bit compilers using x87.
                volatile double sum=(double)source[i+257]+(double)source[i+1];
                sum=sum+(double)source[i-255];sum=sum+(double)source[i+255];
                sum=sum+(double)source[i-1];sum=sum+(double)source[i-257];
                sum=sum+(double)source[i+256];sum=sum+(double)source[i-256];
                volatile double scaled=sum*0.25;
                volatile double difference=scaled-(double)target[i];
                volatile double damped=difference*0.97;
                double value=damped;if(value>120.0)value=120.0;if(value< -120.0)value= -120.0;
                target[i]=(float)value;
            }
        }
        for(int i=0;i<count;++i){volatile float biased=buffers[output][i]+128.0f;pixels[i]=(unsigned char)(int)biased;}
    }
    std::vector<unsigned char> rgba() const {
        std::vector<unsigned char> result((std::size_t)count*4,0);
        for(int i=0;i<count;++i){result[(std::size_t)i*4]=pixels[i];result[(std::size_t)i*4+3]=255;}
        return result; // DXGI R8_UNORM sampling yields (R,0,0,1).
    }
};
}
#endif
