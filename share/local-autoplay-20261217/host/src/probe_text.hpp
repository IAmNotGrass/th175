// Portable FreeType text subset. Original assets are supplied through the mount.
#ifndef TH175_PROBE_TEXT_HPP
#define TH175_PROBE_TEXT_HPP
#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_OUTLINE_H
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <climits>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

namespace probe_text {
inline void ft_check(FT_Error error,const char *operation){if(error)throw std::runtime_error(std::string(operation)+": FreeType error "+std::to_string(error));}
// Text with its \X[...] commands removed (run builder 0f375460). tints[i],
// sizes[i] and weights[i] are the style in effect at byte i of `text` (-1 size
// or weight: the textbox's own; tint -1: no \C, the textbox's own colour); a
// command before the first visible character sets the initial colour. A \C colour
// replaces the textbox colour (the canvas colour, plang TextColor) instead of
// multiplying it: the textbox draw 0f374440 gives each glyph the run colour unless
// a component is negative, then the textbox's (probe_canvas run_color).
// - \C[r,g,b] colour, \S[n] font size, \W[n] weight (atoi of the first
//   parameter); the style copy they change lasts to the end of the text.
// - \R[base|ruby] (',' also separates): the base stays in `text`, bytes
//   [first, last) of it carry the ruby text.
// - Any other single-byte letter: the command is consumed with no effect.
// - \n, \t, \r are escapes, not commands (converted before the '[' test); they
//   stay in `text` for decode(). A '\' with no ']' after "\X[" is dropped and
//   the rest is text.
struct RubySpan {size_t first,last;std::string text;};
struct ColoredText {std::string text;std::vector<std::array<float,3>> tints;std::vector<int> sizes,weights;std::array<float,3> tint={{-1,-1,-1}};std::vector<RubySpan> rubies;};
inline int text_atoi(const std::string &s){
    size_t i=0;while(i<s.size() && (s[i]==' '||s[i]=='\t'||s[i]=='\n'||s[i]=='\r'||s[i]=='\v'||s[i]=='\f'))++i;
    bool negative=false;if(i<s.size() && (s[i]=='+'||s[i]=='-'))negative=s[i++]=='-';
    long long value=0;while(i<s.size() && s[i]>='0' && s[i]<='9' && value<=INT_MAX)value=value*10+(s[i++]-'0');
    if(value>INT_MAX)throw std::runtime_error("textbox command number outside int range");
    return negative?-(int)value:(int)value;
}
inline ColoredText colored_text(const std::string &text){
    if(text.size()>65536)throw std::runtime_error("textbox text exceeds prototype limit");
    ColoredText out;std::array<float,3> current={{-1,-1,-1}};int size=-1,weight=-1;
    auto put=[&](char c){out.text.push_back(c);out.tints.push_back(current);out.sizes.push_back(size);out.weights.push_back(weight);};
    for(size_t i=0;i<text.size();){
        if(text[i]=='\\' && i+1<text.size() && (text[i+1]=='n'||text[i+1]=='t'||text[i+1]=='r')){put(text[i]);put(text[i+1]);i+=2;continue;}
        if(text.compare(i,3,"\\C[")==0){
            i+=3;std::array<float,3> tint;
            for(int component=0;component<3;++component){
                while(i<text.size() && text[i]==' ')++i;unsigned value=0,digits=0;
                while(i<text.size() && text[i]>='0' && text[i]<='9'){value=value*10+text[i++]-'0';++digits;if(value>255)throw std::runtime_error("textbox color outside RGB byte range");}
                while(i<text.size() && text[i]==' ')++i;
                if(!digits || i>=text.size() || text[i++]!=(component==2?']':','))throw std::runtime_error("invalid textbox color command");
                tint[component]=value/255.0f;
            }
            current=tint;
        }else if(text.compare(i,3,"\\R[")==0){
            i+=3;std::vector<std::string> params(1);
            while(i<text.size() && text[i]!=']'){char c=text[i++];if(c==','||c=='|')params.emplace_back();else params.back().push_back(c);}
            if(i>=text.size() || params.size()<2 || params[0].empty() || params[1].empty())throw std::runtime_error("invalid textbox ruby command");
            ++i;
            for(int k=0;k<2;++k)if(params[k].find('\\')!=std::string::npos)throw std::runtime_error("textbox commands inside ruby are not implemented");
            RubySpan span{out.text.size(),0,params[1]};
            for(char c:params[0])put(c);
            span.last=out.text.size();out.rubies.push_back(span);
        }else if(text[i]=='\\' && i+2<text.size() && text[i+1]!=0 && !(text[i+1]&0x80) && text[i+2]=='['){
            char command=text[i+1];size_t close=text.find(']',i+3);
            if(close==std::string::npos){++i;continue;} // the '\' run is freed, "X[..." stays text
            std::vector<std::string> params(1);
            for(size_t k=i+3;k<close;++k){char c=text[k];if(c==','||c=='|')params.emplace_back();else params.back().push_back(c);}
            if(command=='S')size=text_atoi(params[0]);
            else if(command=='W')weight=text_atoi(params[0]);
            i=close+1;
        }else put(text[i++]);
    }
    // The resource tint is the first visible character's colour (or the last command).
    out.tint=current;
    for(size_t i=0;i<out.text.size();++i){char c=out.text[i];if(c!=' ' && c!='\n' && c!='\t' && c!='\r'){out.tint=out.tints[i];break;}}
    return out;
}
struct Codepoint {uint32_t value;unsigned bytes;};
inline std::vector<Codepoint> decode(const std::string &text,bool escapes=true){
    if(text.size()>65536)throw std::runtime_error("textbox text exceeds prototype limit");
    std::vector<Codepoint> out;
    for(size_t i=0;i<text.size();){
        unsigned char first=text[i++];uint32_t value=first;unsigned n=1;
        if(first>=0xc2 && first<=0xdf){value=first&31;n=2;}
        else if(first>=0xe0 && first<=0xef){value=first&15;n=3;}
        else if(first>=0xf0 && first<=0xf4){value=first&7;n=4;}
        else if(first>=0x80 || first==0)throw std::runtime_error("invalid UTF-8 text");
        if(i+n-1>text.size())throw std::runtime_error("truncated UTF-8 text");
        for(unsigned k=1;k<n;++k){unsigned char c=text[i++];if((c&0xc0)!=0x80)throw std::runtime_error("invalid UTF-8 continuation");value=(value<<6)|(c&63);}
        if((n==2 && value<0x80)||(n==3 && value<0x800)||(n==4 && value<0x10000)||value>0x10ffff||(value>=0xd800 && value<=0xdfff))throw std::runtime_error("invalid UTF-8 codepoint");
        if(escapes && value=='\\' && i<text.size()){
            char c=text[i];if(c=='n'||c=='r'||c=='t'){value=c=='n'?'\n':c=='r'?'\r':'\t';++i;}
            else if(i+1<text.size() && text[i+1]=='[')throw std::runtime_error("textbox rich text commands are not implemented");
        }
        out.push_back({value,n});
        if(out.size()>4096)throw std::runtime_error("textbox glyph count exceeds prototype limit");
    }
    return out;
}
struct CharacterOffset {float x=0,y=0;CharacterOffset()=default;CharacterOffset(float x,float y):x(x),y(y){}};
// Native keys contain only the first character; this API does not parse text escapes.
inline uint32_t character_key(const std::string &text){
    if(text.empty() || text[0]==0)return 0;
    unsigned char c=text[0];size_t n=c<128?1:c<224?2:c<240?3:4;
    return decode(text.substr(0,n),false).at(0).value;
}
// composition 0f374440 draws each glyph run at floor(textbox x + run x + offset)
// (0f39f6c0) plus its bearing; `base` is the fractional part of the textbox
// position, so the composed texture can be drawn at the floored position.
inline int ink_position(float logical,float offset,int bearing,float base=0.0f){
    volatile float translated=base+logical;translated=translated+offset;return (int)std::floor(translated)+bearing;
}
struct Options {
    std::string face="ＭＳ ゴシック";
    int size=16,weight=400,codepage=65001,wordwrap=0,wrap_width=-1,quality=0;
    int h_align=0,v_align=0,char_spacing=0,line_spacing=0,margin=0;
    // The textbox height vertical alignment centres in; scripts leave it at -1, a plang
    // STATIC balloon sets its box (notes/28 round 8).
    int box_height=-1;
    std::map<uint32_t,CharacterOffset> character_offsets;
    void set_character_offset(const std::string &text,float x,float y){
        if(codepage!=65001)throw std::runtime_error("character offsets only support UTF-8 codepage 65001");
        if(!std::isfinite(x)||!std::isfinite(y)||std::abs(x)>32768||std::abs(y)>32768)throw std::runtime_error("character offset outside prototype range");
        character_offsets[character_key(text)]=CharacterOffset(x,y);
    }
};
struct Glyph {
    int width=0,height=0,left=0,top=0,advance=0,cell_height=0,offset_y=0;
    std::vector<unsigned char> alpha;
};
struct LayoutGlyph {uint32_t codepoint;float x,y;int width,height;};
struct Bitmap {
    std::array<float,3> tint={{-1,-1,-1}};   // -1: no \C, the textbox's own colour
    // More than one colour: the same atlas split per colour, drawn once each.
    struct Layer {std::array<float,3> tint;std::vector<unsigned char> rgba;};
    std::vector<Layer> layers;
    std::vector<LayoutGlyph> glyphs;
    int width=0,height=0; // logical layout dimensions
    int texture_width=0,texture_height=0,origin_x=0,origin_y=0;
    // Native R8 atlas represented as RGBA: coverage in R, G/B=0, A=255.
    std::vector<unsigned char> rgba;
    // composition draws every glyph run as its own quad from the font atlas (notes/28
    // round 12): a cell of (advance + 2 margin) x (cell height + 2 margin) with the glyph
    // bitmap at (margin, margin), placed at the ink position minus the margin. x, y are
    // relative to the texture origin; ax, ay where the cell sits in `atlas` (RGBA like
    // `rgba`, cells kept apart by blank texels, so a border shader reading past a cell
    // reads nothing, as it reads the next cell's margin in the native atlas).
    // `key`: composition's glyph cache key for the run (0f37b7a0, "%s:%d:%d:%d:%s": face,
    // size, weight, margin, the character's UTF-8).
    struct Cell {int x,y,w,h,ax,ay;std::array<float,3> tint;std::string key;};
    std::vector<Cell> cells;
    int atlas_width=0,atlas_height=0;
    std::vector<unsigned char> atlas;
};
inline std::string glyph_key(const std::string &face,int size,int weight,int margin,uint32_t codepoint){
    std::string utf8;
    if(codepoint<0x80)utf8+=(char)codepoint;
    else if(codepoint<0x800){utf8+=(char)(0xc0|codepoint>>6);utf8+=(char)(0x80|(codepoint&0x3f));}
    else if(codepoint<0x10000){utf8+=(char)(0xe0|codepoint>>12);utf8+=(char)(0x80|((codepoint>>6)&0x3f));utf8+=(char)(0x80|(codepoint&0x3f));}
    else{utf8+=(char)(0xf0|codepoint>>18);utf8+=(char)(0x80|((codepoint>>12)&0x3f));utf8+=(char)(0x80|((codepoint>>6)&0x3f));utf8+=(char)(0x80|(codepoint&0x3f));}
    return face+":"+std::to_string(size)+":"+std::to_string(weight)+":"+std::to_string(margin)+":"+utf8;
}
template<class P> void build_cells(Bitmap &out,const std::vector<const P*> &order,int margin){
    const int gap=8;
    std::vector<const P*> inked;for(auto *p:order)if(p->glyph.width && p->glyph.height)inked.push_back(p);
    if(inked.empty())return;
    long total=gap;int widest=0;
    for(auto *p:inked){int w=p->glyph.advance+2*margin;widest=std::max(widest,w);total+=w+gap;}
    int width=1;while(width<widest+2*gap || width<std::min(total,1024L))width*=2;
    std::vector<Bitmap::Cell> cells;int x=gap,y=gap,row=0;
    for(auto *p:inked){int w=p->glyph.advance+2*margin,h=p->glyph.cell_height+2*margin;
        if(x+w+gap>width){x=gap;y+=row+gap;row=0;}
        cells.push_back({p->x-margin-out.origin_x,p->y-margin-out.origin_y,w,h,x,y,p->tint,p->key});
        x+=w+gap;row=std::max(row,h);}
    int height=1;while(height<y+row+gap)height*=2;
    if(width>8192 || height>8192)return; // drawn from the composed texture instead
    std::vector<unsigned char> rgba((size_t)width*height*4);for(size_t i=3;i<rgba.size();i+=4)rgba[i]=255;
    for(size_t i=0;i<inked.size();++i){const auto &g=inked[i]->glyph;const auto &c=cells[i];
        for(int gy=0;gy<g.height;++gy)for(int gx=0;gx<g.width;++gx)
            rgba[((size_t)(c.ay+margin+gy)*width+c.ax+margin+gx)*4]=g.alpha[(size_t)gy*g.width+gx];}
    out.cells=std::move(cells);out.atlas_width=width;out.atlas_height=height;out.atlas=std::move(rgba);
}
// font_ft default gamma/quantization, confirmed against all 256 snapshot LUT entries.
inline unsigned char coverage(unsigned char value){
    int power=(int)(std::pow(value/255.0,(double)0.6f)*255.0);
    int scaled=std::min(255,std::max(0,(int)((power*2)/1.9)));
    return value<15?(scaled&0xf0):(scaled|0x0f);
}
class Fonts {
    struct Face {
        std::vector<char> bytes;FT_Face handle=nullptr;
        ~Face(){if(handle)FT_Done_Face(handle);}
    };
    FT_Library library_=nullptr;
    std::map<std::string,std::shared_ptr<Face>> faces_;
public:
    ~Fonts(){faces_.clear();if(library_)FT_Done_FreeType(library_);}
    Fonts()=default;Fonts(const Fonts&)=delete;Fonts& operator=(const Fonts&)=delete;
    unsigned generation=0;   // counts add(): a render may resolve a face differently afterwards
    void add(const std::string &alias,const std::vector<char> &bytes){
        if(alias.empty() || bytes.empty() || bytes.size()>64*1024*1024)throw std::runtime_error("invalid font alias/data");
        ++generation;
        if(!library_)ft_check(FT_Init_FreeType(&library_),"FT_Init_FreeType");
        std::shared_ptr<Face> face(new Face);face->bytes=bytes;
        ft_check(FT_New_Memory_Face(library_,(const FT_Byte*)face->bytes.data(),face->bytes.size(),0,&face->handle),"FT_New_Memory_Face");
        ft_check(FT_Select_Charmap(face->handle,FT_ENCODING_UNICODE),"FT_Select_Charmap");
        if(!FT_IS_SCALABLE(face->handle) || !face->handle->units_per_EM)throw std::runtime_error("non-scalable fonts are not implemented");
        faces_[alias]=face;
        std::string family=face->handle->family_name?face->handle->family_name:"";
        std::string style=face->handle->style_name?face->handle->style_name:"";
        if(!family.empty())faces_[family+(style.empty()?"":" "+style)]=face;
    }
    bool has(const std::string &alias)const{return faces_.count(alias)!=0;}
    Glyph glyph(uint32_t codepoint,unsigned utf8_bytes,const Options &o){return glyph(codepoint,utf8_bytes,o,o.size,o.weight);}
    Glyph glyph(uint32_t codepoint,unsigned utf8_bytes,const Options &o,int size,int weight){
        auto found=faces_.find(o.face);if(found==faces_.end())found=faces_.find("_default");if(found==faces_.end())throw std::runtime_error("font alias not registered: "+o.face);
        FT_Face face=found->second->handle;
        ft_check(FT_Set_Pixel_Sizes(face,size,size),"FT_Set_Pixel_Sizes");
        FT_Int32 flags=FT_LOAD_NO_BITMAP;
        if(utf8_bytes!=1)flags|=FT_LOAD_NO_HINTING|FT_LOAD_NO_AUTOHINT;
        ft_check(FT_Load_Char(face,codepoint,flags),"FT_Load_Char");
        FT_GlyphSlot slot=face->glyph;
        if(weight!=400 && slot->format==FT_GLYPH_FORMAT_OUTLINE)ft_check(FT_Outline_Embolden(&slot->outline,(weight-400)/100),"FT_Outline_Embolden");
        ft_check(FT_Render_Glyph(slot,FT_RENDER_MODE_NORMAL),"FT_Render_Glyph");
        const FT_Bitmap &bitmap=slot->bitmap;
        if(bitmap.pixel_mode!=FT_PIXEL_MODE_GRAY && bitmap.pixel_mode!=FT_PIXEL_MODE_MONO && bitmap.width*bitmap.rows!=0)throw std::runtime_error("unsupported FreeType bitmap pixel mode");
        Glyph g;g.width=bitmap.width;g.height=bitmap.rows;g.left=slot->bitmap_left;g.top=slot->bitmap_top;
        g.advance=std::max((int)(slot->metrics.horiAdvance/64),g.width);
        g.cell_height=std::max((int)(slot->metrics.vertAdvance/64),g.height);
        // font_ft 07da2c40: y_ppem (size +0xe) * (face +0x48 descender + face +0x4a height)
        // / units_per_EM, the product unsigned and the division signed. (Not ascender +
        // descender: that put every glyph too high, 3 px at size 16 in Source Han Serif.)
        int baseline=(int)((uint32_t)face->size->metrics.y_ppem*(uint32_t)((int)face->descender+(int)face->height))/(int)face->units_per_EM;
        g.offset_y=std::min((int)(slot->metrics.vertAdvance/64),baseline)-slot->bitmap_top;
        g.alpha.resize((size_t)g.width*g.height);
        for(int y=0;y<g.height;++y){const unsigned char *row=bitmap.buffer+(bitmap.pitch<0?(g.height-1-y)*(-bitmap.pitch):y*bitmap.pitch);
            for(int x=0;x<g.width;++x)g.alpha[(size_t)y*g.width+x]=coverage(bitmap.pixel_mode==FT_PIXEL_MODE_MONO?(row[x/8]&(128>>(x%8))?255:0):row[x]);}
        return g;
    }
    Bitmap render(const std::string &text,const Options &o,float base_x=0.0f,float base_y=0.0f){
        if(o.size<1 || o.size>256 || o.weight<100 || o.weight>900 || o.margin<0 || o.margin>128)throw std::runtime_error("invalid textbox raster options");
        auto formatted=colored_text(text);auto codepoints=decode(formatted.text);Bitmap out;out.tint=formatted.tint;
        // Colour of each decoded codepoint; an escaped \n/\r/\t spans two bytes.
        // \S and \W: the size and weight each glyph is rasterized with; lines still
        // start at the textbox's own size (layout 0f375b10 reads the style, not the run).
        std::vector<std::array<float,3>> glyph_tints;std::vector<int> glyph_sizes,glyph_weights;{const std::string &t=formatted.text;size_t byte=0;
            for(auto cp:codepoints){glyph_tints.push_back(formatted.tints.empty()?out.tint:formatted.tints[std::min(byte,formatted.tints.size()-1)]);
                int size=formatted.sizes.empty()?-1:formatted.sizes[std::min(byte,formatted.sizes.size()-1)],weight=formatted.weights.empty()?-1:formatted.weights[std::min(byte,formatted.weights.size()-1)];
                if(size<0)size=o.size;if(weight<0)weight=o.weight;
                if(size<1 || size>256 || weight<100 || weight>900)throw std::runtime_error("textbox \\S/\\W outside implemented range");
                glyph_sizes.push_back(size);glyph_weights.push_back(weight);
                bool escaped=byte+1<t.size() && t[byte]=='\\' && (t[byte+1]=='n'||t[byte+1]=='r'||t[byte+1]=='t');byte+=escaped?2:cp.bytes;}}
        if(codepoints.empty())return out; // Empty text needs neither a face nor a placeholder texture.
        if(o.codepage!=65001)throw std::runtime_error("textbox only supports UTF-8 codepage 65001");
        if(o.wordwrap!=0)throw std::runtime_error("textbox automatic wordwrap is not implemented");
        if(o.quality!=0)throw std::runtime_error("textbox nondefault quality is not implemented");
        struct Placement{Glyph glyph;int x,y;uint32_t codepoint;std::array<float,3> tint;float lx=0,ly=0;std::string key;};std::vector<Placement> placed;
        // Ruby (0f375460, layout 0f375b10, drawing 0f374440): the ruby runs use their
        // own style (constructor 0f373b30, textbox +0x24), size 8, weight 0 and face
        // "ＭＳ ゴシック", none changed by a setter (fontface 0f374ec0 writes only the
        // base style's name). No font has that alias, so font_ft uses `_default`
        // (default.fnt), not the base face. Weight 0: font_ft thins the outline by
        // (0-400)/100 = -4 (FT_Outline_Embolden, 26.6 units). Only the first base run
        // carries the ruby; its line gets (int)ruby height + run height + 1.
        struct RubyLayout{size_t first_cp,last_cp,first_glyph=0,last_glyph=0;std::vector<Glyph> glyphs;std::vector<uint32_t> codepoints;std::array<float,3> tint;bool placed=false;};
        std::vector<RubyLayout> rubies;
        {std::vector<size_t> cp_byte;size_t byte=0;const std::string &t=formatted.text;
            for(auto cp:codepoints){cp_byte.push_back(byte);bool escaped=byte+1<t.size() && t[byte]=='\\' && (t[byte+1]=='n'||t[byte+1]=='r'||t[byte+1]=='t');byte+=escaped?2:cp.bytes;}
            for(auto &r:formatted.rubies){RubyLayout l;l.first_cp=l.last_cp=SIZE_MAX;
                for(size_t ci=0;ci<cp_byte.size();++ci)if(cp_byte[ci]>=r.first && cp_byte[ci]<r.last){if(l.first_cp==SIZE_MAX)l.first_cp=ci;l.last_cp=ci;}
                if(l.first_cp==SIZE_MAX)throw std::runtime_error("textbox ruby without base text");
                Options ro=o;ro.face=Options().face;ro.size=8;ro.weight=0;
                for(auto rc:decode(r.text)){l.glyphs.push_back(glyph(rc.value,rc.bytes,ro));l.codepoints.push_back(rc.value);}
                if(l.glyphs.empty())throw std::runtime_error("textbox ruby without ruby text");
                l.tint=glyph_tints[l.first_cp];rubies.push_back(std::move(l));}}
        struct Line{size_t first,last;int width,height,y;};std::vector<Line> lines;
        // Layout 0f375b10: every run but a line's last adds char_spacing to the
        // line width. A '\n' is a glyphless run counted at the start of the next
        // line, so lines after a newline are char_spacing wider (this changes
        // width and alignment, not glyph positions).
        size_t first=0,ink_pixels=0;int x=0,y=0,line_height=o.size,lead=0;
        auto finish=[&](bool newline){int w=lead+x;if(!newline && placed.size()>first)w-=o.char_spacing;lines.push_back({first,placed.size(),w,line_height,y});out.width=std::max(out.width,w);out.height=std::max(out.height,y+line_height+o.line_spacing);first=placed.size();x=0;y+=line_height+o.line_spacing;line_height=o.size;lead=newline?o.char_spacing:0;};
        for(size_t ci=0;ci<codepoints.size();++ci){auto cp=codepoints[ci];
            if(cp.value=='\n'){finish(true);continue;}
            if(cp.value=='\r'||cp.value=='\t')continue; // The run builder (0f375460) frees these runs.
            if(cp.value<32)throw std::runtime_error("unsupported textbox control character");
            Glyph g=glyph(cp.value,cp.bytes,o,glyph_sizes[ci],glyph_weights[ci]);ink_pixels+=g.alpha.size();if(ink_pixels>16*1024*1024)throw std::runtime_error("textbox glyph masks exceed prototype limit");
            int run_height=g.cell_height;
            for(auto &r:rubies){if(r.first_cp==ci){run_height=r.glyphs[0].cell_height+g.cell_height+1;r.first_glyph=placed.size();r.placed=true;}if(r.last_cp==ci)r.last_glyph=placed.size();}
            line_height=std::max(line_height,run_height);
            placed.push_back({std::move(g),x,0,cp.value,glyph_tints[ci],0,0,glyph_key(o.face,glyph_sizes[ci],glyph_weights[ci],o.margin,cp.value)});x+=placed.back().glyph.advance+o.char_spacing;
            if(std::abs(x)>32768 || std::abs(y)>32768)throw std::runtime_error("textbox layout exceeds prototype limit");
        }
        if(codepoints.back().value!='\n')finish(false);
        int min_x=0,min_y=0,max_x=0,max_y=0;
        for(auto line:lines){
            float shift=o.h_align==1?(o.wrap_width-line.width)*0.5f:o.h_align==2?o.wrap_width-line.width:0;
            float vertical=o.v_align==1?(o.box_height-out.height)*0.5f:o.v_align==2?o.box_height-out.height:0;
            // Original alignment also uses the default (-1) wrap width as its anchor.
            for(size_t i=line.first;i<line.last;++i){auto &p=placed[i];float logical_x=p.x+shift,logical_y=line.y+line.height-p.glyph.cell_height+vertical;p.lx=logical_x;p.ly=logical_y;
                out.glyphs.push_back({p.codepoint,logical_x,logical_y,p.glyph.advance,p.glyph.cell_height});
                auto offset=o.character_offsets.find(p.codepoint);
                CharacterOffset delta=offset==o.character_offsets.end()?CharacterOffset():offset->second;
                // Offsets are copied into a run at settext, without changing its layout.
                p.x=ink_position(logical_x,delta.x,p.glyph.left,base_x);p.y=ink_position(logical_y,delta.y,p.glyph.offset_y,base_y);
                if(p.glyph.width && p.glyph.height){min_x=std::min(min_x,p.x);min_y=std::min(min_y,p.y);max_x=std::max(max_x,p.x+p.glyph.width);max_y=std::max(max_y,p.y+p.glyph.height);}}
        }
        std::vector<Placement> ruby_placed;
        for(auto &r:rubies){
            if(!r.placed)continue;
            const Placement &a=placed[r.first_glyph],&b=placed[r.last_glyph];
            float total=0.0f;for(auto &g:r.glyphs)total=total+(float)g.advance;
            float n=(float)(int)r.glyphs.size(),r0=(float)r.glyphs[0].advance;
            float span=((float)b.glyph.advance+b.lx)-a.lx;
            float step=span/n,offset;
            if(r0<=step)offset=(n*step-span)*0.5f-(step*0.5f-r0*0.5f);
            else{offset=(total-span)*0.5f;step=r0;}
            float rx=a.lx-offset;
            int ry=ink_position((a.ly-(float)r.glyphs[0].cell_height)-1.0f,0.0f,0,base_y);
            for(auto &g:r.glyphs){
                Placement p{g,ink_position(rx,0.0f,g.left,base_x),ry+g.offset_y,0,r.tint,0,0,glyph_key(Options().face,8,0,o.margin,r.codepoints[&g-&r.glyphs[0]])};
                if(p.glyph.width && p.glyph.height){min_x=std::min(min_x,p.x);min_y=std::min(min_y,p.y);max_x=std::max(max_x,p.x+p.glyph.width);max_y=std::max(max_y,p.y+p.glyph.height);}
                ruby_placed.push_back(std::move(p));rx=rx+step;}
        }
        out.origin_x=min_x-o.margin;out.origin_y=min_y-o.margin;
        out.texture_width=max_x-min_x+o.margin*2;out.texture_height=max_y-min_y+o.margin*2;
        if(out.texture_width<=0 || out.texture_height<=0)return out;
        if(out.texture_width>8192 || out.texture_height>8192 || (size_t)out.texture_width*out.texture_height>16*1024*1024)throw std::runtime_error("textbox bitmap exceeds prototype limit");
        auto blank=[&]{std::vector<unsigned char> rgba((size_t)out.texture_width*out.texture_height*4);for(size_t i=3;i<rgba.size();i+=4)rgba[i]=255;return rgba;};
        auto stamp=[&](std::vector<unsigned char> &rgba,const Placement &p){for(int gy=0;gy<p.glyph.height;++gy)for(int gx=0;gx<p.glyph.width;++gx){
            size_t index=((size_t)(p.y+gy-out.origin_y)*out.texture_width+p.x+gx-out.origin_x)*4;
            unsigned a=p.glyph.alpha[(size_t)gy*p.glyph.width+gx],old=rgba[index];rgba[index]=a+(old*(255-a)+127)/255;}};
        out.rgba=blank();
        // Per-glyph cells, in the order composition 0f374440 draws them: each base run,
        // then the ruby glyphs of the run that carries them. Runs without ink (spaces)
        // are left out; their cells hold no coverage.
        {std::vector<const Placement*> order;size_t base_count=placed.size();
            for(size_t i=0;i<base_count;++i){order.push_back(&placed[i]);
                size_t next=0;for(auto &r:rubies){if(!r.placed)continue;
                    if(r.first_glyph==i)for(size_t k=0;k<r.glyphs.size();++k)order.push_back(&ruby_placed[next+k]);
                    next+=r.glyphs.size();}}
            build_cells(out,order,o.margin);}
        for(auto &p:ruby_placed)placed.push_back(std::move(p));
        for(auto &p:placed)stamp(out.rgba,p);
        for(auto &p:placed){
            if(!p.glyph.width || !p.glyph.height)continue;
            auto layer=std::find_if(out.layers.begin(),out.layers.end(),[&](const Bitmap::Layer &l){return l.tint==p.tint;});
            if(layer==out.layers.end()){out.layers.push_back({p.tint,blank()});layer=out.layers.end()-1;}
            stamp(layer->rgba,p);
        }
        if(out.layers.size()<2)out.layers.clear();
        return out;
    }
};
}
#endif
