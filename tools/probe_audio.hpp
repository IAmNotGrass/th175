// Portable CPU mixer. WAV decoding uses SDL. Wasm decodes OGG with libvorbis;
// the Linux reference uses a local ffmpeg process without a shell.
#ifndef TH175_PROBE_AUDIO_HPP
#define TH175_PROBE_AUDIO_HPP
#include <SDL3/SDL.h>
#ifdef __EMSCRIPTEN__
#include <vorbis/vorbisfile.h>
#else
#include <sys/wait.h>
#endif
#include <unistd.h>
#include <fcntl.h>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <set>
#include <vector>
#include <memory>
#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>
#include <string>
#include <fstream>
#include <sstream>
namespace probe_audio {
struct Sound {
    // Live sounds, for the host's TH175_MEMSTAT report.
    static std::set<const Sound*> &live(){static std::set<const Sound*> sounds;return sounds;}
    struct Registration{const Sound *owner;explicit Registration(const Sound *o):owner(o){live().insert(o);}
        ~Registration(){live().erase(owner);}Registration(const Registration&)=delete;Registration &operator=(const Registration&)=delete;};
    Registration registration{this};
    std::string path;int type=1,polyphony_type=0,polyphony_max=0,interval=0;
    int source_rate=48000;
    float volume=1;size_t loop_begin=0,loop_end=SIZE_MAX;uint64_t last_play=0;
    std::vector<float> pcm; // F32 stereo at 48000 Hz, loaded on demand for BGM.
    // Length of the decoded sound in 48 kHz frames; kept when the PCM is released.
    size_t frame_count=0;
    // Decoded and ready to play: `pcm` holds the start of the sound, and all of it once
    // `complete`. The browser build decodes a BGM while it plays (decode_until); a whole
    // track at once is half a second of the page's only thread, which stops the picture and
    // underruns the audio output at every music change.
    bool ready()const{return !pcm.empty();}
    bool complete=true;
    void release_pcm(){std::vector<float>().swap(pcm);}
    // Drop everything decoded; the next play decodes again.
    void unload(){
        release_pcm();
#ifdef __EMSCRIPTEN__
        stream_.reset();complete=true;
#endif
    }
#ifdef __EMSCRIPTEN__
    // An OGG decode in progress. It runs the same steps a whole-track decode does (4,096
    // frames read, converted and drained at a time, then a final flush), so the samples are
    // the same; it only stops between steps.
    struct OggStream {
        OggVorbis_File file{};bool opened=false;SDL_AudioStream *stream=nullptr;int channels=0,rate=0,section=0;std::vector<float> chunk;
        ~OggStream(){if(stream)SDL_DestroyAudioStream(stream);if(opened)ov_clear(&file);}
    };
    std::unique_ptr<OggStream> stream_;
    void open_ogg(){
        auto s=std::make_unique<OggStream>();
        if(ov_fopen(path.c_str(),&s->file))throw std::runtime_error("OGG open failed");
        s->opened=true;
        vorbis_info *info=ov_info(&s->file,-1);
        if(!info || info->channels<1 || info->channels>8 || info->rate<=0)throw std::runtime_error("invalid OGG format");
        source_rate=s->rate=info->rate;s->channels=info->channels;
        // Resample while decoding (one SDL stream), so only the 48 kHz result is
        // held: decoding a whole track, converting it and copying it kept three
        // copies of a BGM in the wasm heap at once (notes/29).
        SDL_AudioSpec src={SDL_AUDIO_F32,s->channels,s->rate},dst={SDL_AUDIO_F32,2,48000};
        s->stream=SDL_CreateAudioStream(&src,&dst);if(!s->stream)throw std::runtime_error(SDL_GetError());
        ogg_int64_t total=ov_pcm_total(&s->file,-1);
        if(total>0)pcm.reserve((size_t)(total*48000/s->rate+4096)*2);
        stream_=std::move(s);complete=false;
    }
    void drain_ogg(){
        SDL_AudioStream *stream=stream_->stream;int available=SDL_GetAudioStreamAvailable(stream);if(available<=0)return;
        if(pcm.size()+(size_t)available/sizeof(float)>64*1024*1024)throw std::runtime_error("OGG memory limit");
        size_t at=pcm.size();pcm.resize(at+available/sizeof(float));
        int got=SDL_GetAudioStreamData(stream,pcm.data()+at,available);if(got<0)throw std::runtime_error(SDL_GetError());
        pcm.resize(at+got/sizeof(float));
        for(size_t i=at;i<pcm.size();++i)if(!std::isfinite(pcm[i]))throw std::runtime_error("non-finite audio sample");
    }
#endif
    // Decode until `frames` 48 kHz frames are held or the sound is complete.
    void decode_until(size_t frames){
#ifdef __EMSCRIPTEN__
        auto &s=stream_;
        while(!complete && pcm.size()/2<frames){
            float **planes=nullptr;long count=ov_read_float(&s->file,&planes,4096,&s->section);
            if(count<0)throw std::runtime_error("OGG decode failed");
            if(count==0){
                if(!SDL_FlushAudioStream(s->stream))throw std::runtime_error(SDL_GetError());
                drain_ogg();s.reset();complete=true;finish();break;
            }
            auto *part=ov_info(&s->file,s->section);if(!part || part->channels!=s->channels || part->rate!=s->rate)throw std::runtime_error("changing OGG format is unsupported");
            s->chunk.resize((size_t)count*s->channels);for(long i=0;i<count;i++)for(int c=0;c<s->channels;c++)s->chunk[i*s->channels+c]=planes[c][i];
            if(!SDL_PutAudioStreamData(s->stream,s->chunk.data(),(int)(s->chunk.size()*sizeof(float))))throw std::runtime_error(SDL_GetError());
            drain_ogg();
        }
#else
        (void)frames;
#endif
    }
    void configure(const std::string &text){
        if(type==4){std::ifstream f(path,std::ios::binary);char header[128]={};f.read(header,sizeof(header));
            for(int i=0;i+16<128;i++)if(std::memcmp(header+i,"\x01vorbis",7)==0){uint32_t rate;std::memcpy(&rate,header+i+12,4);if(rate>0 && rate<=192000)source_rate=rate;break;}}
        std::istringstream input(text);std::string row;
        while(std::getline(input,row)){size_t at=row.find('=');if(at==std::string::npos)continue;std::string key=row.substr(0,at),value=row.substr(at+1);if(!value.empty() && value.back()=='\r')value.pop_back();
            if(key=="volume")volume=std::stof(value);
            else if(key=="interval")interval=std::stoi(value);
            else if(key=="maxpolyphony")polyphony_max=0; // Original atoi starts at "polyphony=", so it yields zero.
            else if(key=="polyphony"){if(value=="POLYPHONY_COUNTLIMIT")polyphony_type=1;else if(value=="POLYPHONY_INTERRUPT")polyphony_type=2;else if(value=="POLYPHONY_INTERVAL")polyphony_type=3;else if(value=="POLYPHONY_INTERVAL_INTERRUPT")polyphony_type=4;else polyphony_type=0;}
            else if(key=="repeatstart")loop_begin=(size_t)(std::stoll(value)*48000LL/source_rate);
            else if(key=="repeatend"){long long end=std::stoll(value);loop_end=end>0?(size_t)(end*48000LL/source_rate):SIZE_MAX;}
        }
        if(!std::isfinite(volume) || volume<0 || interval<0)throw std::runtime_error("invalid audio configuration");
    }
    void load(){
        if(ready())return;
        if(type==1){
            SDL_AudioSpec src;Uint8 *raw=nullptr;Uint32 size=0;
            if(!SDL_LoadWAV(path.c_str(),&src,&raw,&size))throw std::runtime_error(std::string("WAV decode: ")+SDL_GetError());
            source_rate=src.freq;
            SDL_AudioSpec dst={SDL_AUDIO_F32,2,48000};Uint8 *data=nullptr;int length=0;
            bool ok=SDL_ConvertAudioSamples(&src,raw,size,&dst,&data,&length);SDL_free(raw);
            if(!ok)throw std::runtime_error(std::string("WAV conversion: ")+SDL_GetError());
            pcm.resize(length/4);std::memcpy(pcm.data(),data,length);SDL_free(data);
        }else{
#ifdef __EMSCRIPTEN__
            // Decode the user's original OGG in Wasm; browsers cannot fork ffmpeg. Only the
            // Leave enough samples for the initial spectrum window. The
            // mixer continues from this packet boundary on the next tick.
            try{open_ogg();decode_until(source_rate>=24000?4800:9600);}catch(...){unload();throw;}
            return;
#else
            int descriptors[2];if(pipe(descriptors))throw std::runtime_error("OGG decoder pipe");
            pid_t pid=fork();if(pid<0){close(descriptors[0]);close(descriptors[1]);throw std::runtime_error("OGG decoder fork");}
            if(pid==0){dup2(descriptors[1],1);close(descriptors[0]);close(descriptors[1]);int nullfd=open("/dev/null",O_RDONLY);if(nullfd>=0){dup2(nullfd,0);close(nullfd);}execl("/usr/bin/ffmpeg","ffmpeg","-v","error","-nostdin","-i",path.c_str(),"-f","f32le","-ar","48000","-ac","2","pipe:1",(char*)nullptr);_exit(127);}
            close(descriptors[1]);std::vector<unsigned char> bytes;unsigned char block[65536];bool failed=false;
            for(;;){ssize_t n=read(descriptors[0],block,sizeof(block));if(n<0 && errno==EINTR)continue;if(n<=0){failed=n<0;break;}if(bytes.size()+(size_t)n>256*1024*1024){failed=true;break;}bytes.insert(bytes.end(),block,block+n);}
            close(descriptors[0]);int result=0;while(waitpid(pid,&result,0)<0 && errno==EINTR){}
            if(failed || !WIFEXITED(result) || WEXITSTATUS(result) || bytes.empty() || bytes.size()%8)throw std::runtime_error("OGG decoder failed or exceeded prototype memory limit");
            pcm.resize(bytes.size()/4);std::memcpy(pcm.data(),bytes.data(),bytes.size());
#endif
        }
        for(float x:pcm)if(!std::isfinite(x))throw std::runtime_error("non-finite audio sample");
        finish();
    }
    // The whole sound is decoded (its samples already checked).
    void finish(){
        if(pcm.empty() || pcm.size()%2)throw std::runtime_error("empty/invalid decoded audio");
        frame_count=pcm.size()/2;
    }
};
// external: the voice sounds through another output (the browser's WebSfx, tools/entry_probe.cpp
// web_effects); the mixer steps it as any other and leaves it out of its sum.
struct Voice {std::shared_ptr<Sound> sound;size_t position=0;int repeats=1;uint32_t serial=0;bool external=false;};
class Mixer {
    std::vector<Voice> voices_;
    // The original streams BGM (audio_xa2); decoding whole tracks and keeping
    // them for every BGM object the scripts hold grew without bound (notes/22
    // round 11). The two most recently played BGMs stay decoded; older ones are
    // released when they are not playing and decoded again on their next play.
    std::vector<std::weak_ptr<Sound>> recent_bgm_;
    bool has_voice(const Sound *s)const{for(auto &v:voices_)if(v.sound.get()==s)return true;return false;}
    void remember_bgm(const std::shared_ptr<Sound> &s){
        std::vector<std::weak_ptr<Sound>> kept{s};
        for(auto &w:recent_bgm_){auto old=w.lock();if(!old || old==s)continue;
            if(kept.size()<2 || has_voice(old.get()))kept.push_back(old);else old->unload();}
        recent_bgm_.swap(kept);
    }
    uint32_t serials_=0;
public:
    uint64_t frames=0;float bgm_position=0;int bgm_loops=0;
    // For an output that plays BGM itself (the browser's audio thread, tools/probe_web_audio.hpp):
    // each play is a voice with its own serial, and with track_stops set, stop() lists the BGM
    // voices it ends, so that output can tell a stop from a track that played to its end.
    bool track_stops=false;std::vector<uint32_t> stopped;
    const std::vector<Voice> &voices()const{return voices_;}
    std::vector<Voice> &voices(){return voices_;}
    // A player setting outside the game (the launcher's "no music"): BGM still plays and
    // advances as the scripts see it, it is only left out of the output.
    bool bgm_muted=false;
    // _audio_enable_analyze / _audio_get_freqamount (audio_xa2 08d97a50/08d97880,
    // analysis in the streaming callback 08d92e60). The original refills its two
    // XAudio2 buffers with one ov_read each (up to 0x8000 bytes, 16-bit), so a block
    // is one Vorbis packet's output, N = 1,024 frames at the file's own rate for the
    // usual long blocks, and the table changes about once a frame. For each new block
    // it fills 56 values, octave o (f0 = 55 * 2^o, o = 0..7) and band b
    // (f = f0 + b * (f0 / 7), integer division), of
    //   0.9 * (f ? 2 : 1) / N * sum_i x[i] * cos((f / (N / rate)) * (2 pi / N) * i)
    // with x the block's first-channel 16-bit samples and rate the file's sample
    // rate (the f / (N / rate) is the original's, not a DFT bin). The block decoded
    // last is the one after the block playing (two buffers). Disabled, or without a
    // 16-bit stereo BGM, the table is all zero. The host takes blocks of 1,024
    // source frames from its 48 kHz decode at the source rate's spacing, one block
    // ahead of the play position, and refills the table when that block changes
    // (the browser build too, since its audio goes through the same mixer). Oracle replays pin the value,
    // so none of this is in a trace (notes/22 table entry 62).
    bool analyze=false;
    mutable std::array<double,56> freq_table_{};mutable const Sound *freq_sound_=nullptr;mutable long long freq_block_=-1;
    double freq_amount(unsigned index)const{
        if(!analyze || index>=56)return 0.0;
        const Voice *bgm=nullptr;for(auto &v:voices_)if(v.sound->type==4 && !v.sound->pcm.empty())bgm=&v;
        if(!bgm)return 0.0;
        const auto &pcm=bgm->sound->pcm;const size_t total=pcm.size()/2,N=1024;
        const double rate=(double)bgm->sound->source_rate,spacing=48000.0/rate;
        const long long block=(long long)((double)bgm->position/spacing)/(long long)N+1;
        if(block!=freq_block_ || bgm->sound.get()!=freq_sound_){
            freq_block_=block;freq_sound_=bgm->sound.get();freq_table_.fill(0.0);
            const double first=(double)(block*(long long)N);
            if((size_t)((first+N)*spacing)<total){
                std::array<double,N> x;
                for(size_t i=0;i<N;++i)x[i]=(double)(int)(pcm[(size_t)((first+i)*spacing)*2]*32767.0f);
                const double step=6.283185307179586/(double)N;
                for(unsigned k=0;k<56;++k){
                    const unsigned f0=55u<<(k/7),f=f0+(k%7)*(f0/7);const double w=(double)f/((double)N/rate);
                    double sum=0;for(size_t i=0;i<N;++i)sum+=x[i]*std::cos(w*(step*(double)i));
                    freq_table_[k]=sum*(f?2.0:1.0)/(double)N*0.9;
                }
            }
        }
        return freq_table_[index];
    }
    void stop(const std::shared_ptr<Sound> &s){
        if(track_stops && s->type==4)for(auto &v:voices_)if(v.sound==s)stopped.push_back(v.serial);
        voices_.erase(std::remove_if(voices_.begin(),voices_.end(),[&](const Voice &v){return v.sound==s;}),voices_.end());}
    bool playing(const std::shared_ptr<Sound> &s)const{
        for(auto &v:voices_)if(v.sound==s)return true;return false;}
    void play(const std::shared_ptr<Sound> &s,int repeats){
        s->load();
        if(repeats<0)throw std::runtime_error("negative audio loop count");
        if(s->type==4 || s->polyphony_type==2 || s->polyphony_type==4)stop(s);
        if((s->polyphony_type==3 || s->polyphony_type==4) && frames-s->last_play<(uint64_t)s->interval*48)return;
        size_t count=0;for(auto &v:voices_)count+=v.sound==s;if(s->polyphony_type==1 && count>=(size_t)s->polyphony_max)return;
        // The original has no voice limit a script can hit; a guard against a script
        // piling up voices: at the cap the oldest sound effect is stopped instead.
        if(voices_.size()>=256){
            auto oldest=std::find_if(voices_.begin(),voices_.end(),[](const Voice &v){return v.sound->type!=4;});
            if(oldest==voices_.end())throw std::runtime_error("audio voice limit reached");
            auto victim=oldest->sound;stop(victim);
        }
        Voice voice;voice.sound=s;voice.repeats=repeats;voice.serial=++serials_;voices_.push_back(voice);s->last_play=frames;
        if(s->type==4){bgm_position=0;bgm_loops=0;remember_bgm(s);}
    }
#ifdef __EMSCRIPTEN__
    // Decode one more packet when a frame has slack. Use exactly the same
    // Vorbis and SDL stream as mix(), and never move a voice or its loops.
    // Only warm rates whose spectrum window already fits in 4800 frames.
    void read_ahead(){
        for(auto &voice:voices_){
            auto &s=*voice.sound;
            if(s.type!=4 || s.complete || s.source_rate<24000 ||
               s.pcm.size()/2>=voice.position+48000*6)continue;
            stream_until(s,s.pcm.size()/2+1);
            break;
        }
    }
#endif
    static void stream_until(Sound &s,size_t target){
        try{s.decode_until(target);}catch(const std::exception &e){
            printf("AUDIO stream ended early: %s\n",e.what());s.complete=true;
#ifdef __EMSCRIPTEN__
            s.stream_.reset();
#endif
            s.frame_count=s.pcm.size()/2;
        }
    }
    // split: BGM is left out of the sum (an output that plays it itself), and the sum is not
    // clamped (that output clamps it with the BGM). Every voice still advances the same way.
    std::vector<float> mix(size_t count,bool split=false){
        std::vector<float> out(count*2,0);
        for(auto &v:voices_){auto &s=*v.sound;
            // A track still decoding gets this mix and the next frequency-analysis block
            // (two 1,024-frame blocks at the source rate ahead), with room to spare. A decode
            // that fails part way ends the track there.
            if(!s.complete)stream_until(s,v.position+count+4800);
            size_t total=s.pcm.size()/2,end=std::min(total,s.loop_end);
            // Mix a contiguous stereo run per loop boundary. Preserve voice
            // order and sample arithmetic, including silent BGM advancement.
            for(size_t i=0;i<count;){
                if(v.position>=end){if(v.repeats==1 || s.loop_begin>=end){v.position=total;break;}if(v.repeats>1)--v.repeats;v.position=s.loop_begin;if(s.type==4)++bgm_loops;}
                const size_t n=std::min(count-i,end-v.position);
                if(!v.external && (s.type!=4 || (!split && !bgm_muted))){
                    const float *src=s.pcm.data()+2*v.position;
                    float *dst=out.data()+2*i;
                    for(size_t j=0;j<2*n;++j)dst[j]+=src[j]*s.volume;
                }
                v.position+=n;i+=n;
            }
            if(s.type==4)bgm_position=(float)v.position/48000;
        }
        voices_.erase(std::remove_if(voices_.begin(),voices_.end(),[](const Voice &v){return v.position>=v.sound->pcm.size()/2;}),voices_.end());
        if(!split)for(float &x:out)x=std::max(-1.0f,std::min(1.0f,x));
        frames+=count;return out;
    }
};
}
#endif
