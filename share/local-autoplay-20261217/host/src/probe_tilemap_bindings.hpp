// Included after the diagnostic host's resource and Canvas helpers.
#ifndef TH175_PROBE_TILEMAP_BINDINGS_HPP
#define TH175_PROBE_TILEMAP_BINDINGS_HPP
static RenderMetadata *tile_view(HSQUIRRELVM v,SQInteger index=1){
    // A map is a table (see tile_restore); its state is reached through its layer view.
    if(sq_gettype(v,index)==OT_TABLE){
        SQInteger top=sq_gettop(v);sq_push(v,index);sq_pushstring(v,"layer",-1);
        if(SQ_FAILED(sq_rawget(v,-2))){sq_settop(v,top);throw std::runtime_error("invalid tilemap table");}
        SQUserPointer p=nullptr;bool ok=SQ_SUCCEEDED(sq_getinstanceup(v,-1,&p,&render_type_tag))&&p&&((RenderMetadata*)p)->tile_state;sq_settop(v,top);
        if(!ok)throw std::runtime_error("invalid tilemap table");
        auto object=(RenderMetadata*)p;object->tile_state->valid();return object;
    }
    SQUserPointer p=nullptr;if(SQ_FAILED(sq_getinstanceup(v,index,&p,&render_type_tag))||!p||!((RenderMetadata*)p)->tile_state)throw std::runtime_error("invalid tilemap instance");
    auto object=(RenderMetadata*)p;object->tile_state->valid();return object;
}
static void push_tile_view(HSQUIRRELVM v,const std::string &kind,const std::shared_ptr<probe_tilemap::State> &state,const std::shared_ptr<probe_canvas::TileImages> &images,unsigned index){
    std::unique_ptr<RenderMetadata> m(new RenderMetadata);m->kind=kind;m->tile_state=state;m->tile_images=images;m->tile_index=index;
    if(kind=="tile_layer"){m->tile_layer=std::make_shared<probe_canvas::TileLayer>();m->tile_layer->map=state;m->tile_layer->images=images;m->tile_layer->index=index;}
    push_metadata(v,m.release());
}
static int tile_property(const std::string &name){
    const char *keys[]={"shape","left","top","width","height","maskbits","barrier"};for(int i=0;i<7;++i)if(name==keys[i])return i;
    if(name.size()==5&&name.compare(0,4,"flag")==0&&name[4]>='0'&&name[4]<='9')return 7+name[4]-'0';
    if(name.size()==6&&name.compare(0,5,"value")==0&&name[5]>='0'&&name[5]<='9')return 17+name[5]-'0';return -1;
}
static SQInteger tile_get(HSQUIRRELVM v){try{
    auto o=tile_view(v);auto &s=*o->tile_state;if(sq_gettop(v)!=2)throw std::runtime_error("invalid tilemap getter arguments");
    // A null-error miss lets Squirrel consult the instance default delegate.
    // Throwing here would hide weakref/tostring/getclass used by game scripts.
    if((o->kind=="tile_layers"||o->kind=="tile_chips")&&sq_gettype(v,2)==OT_STRING){sq_reseterror(v);return SQ_ERROR;}
    if(o->kind=="tile_layers"||o->kind=="tile_chips"){
        SQInteger index;if(SQ_FAILED(sq_getinteger(v,2,&index)))throw std::runtime_error("tilemap index must be integer");
        if(o->kind=="tile_layers"){if(index<0||(size_t)index>=s.layers.size())throw std::runtime_error("tilemap layer not found");push_tile_view(v,"tile_layer",o->tile_state,o->tile_images,index);return 1;}
        if(index<0||index>=65535||!s.chips.count(index)){sq_pushnull(v);return 1;}push_tile_view(v,"tile_chip",o->tile_state,o->tile_images,index);return 1;
    }
    const SQChar *key;if(SQ_FAILED(sq_getstring(v,2,&key)))throw std::runtime_error("tilemap property must be string");std::string name=key;
    if(o->kind=="tile_map"){if(name=="cols")sq_pushinteger(v,s.cols);else if(name=="rows")sq_pushinteger(v,s.rows);else if(name=="gridsize")sq_pushinteger(v,s.grid);else if(name=="numlayer")sq_pushinteger(v,s.layers.size());else{sq_reseterror(v);return SQ_ERROR;}return 1;}
    if(o->kind=="tile_chip"){auto &chip=s.chips.at(o->tile_index);if(name=="source_file")sq_pushstring(v,chip.sprite.path.c_str(),-1);else{int field=tile_property(name);if(field<0){sq_reseterror(v);return SQ_ERROR;}sq_pushinteger(v,chip.fields[field]);}return 1;}
    sq_reseterror(v);return SQ_ERROR;
}catch(const std::exception &e){return sq_throwerror(v,e.what());}}
// tilemap.avs (0f3f77a0): the map is a table with `layer`/`chip` slots and a
// delegate holding _get (0f3f7430: cols/rows/gridsize/numlayer, else "index not
// found") and _set (0f3f75d0: always "can't set value"). The native builds a new
// delegate per map; one shared table behaves the same.
static SQInteger tile_map_get(HSQUIRRELVM v){try{
    auto o=tile_view(v);auto &s=*o->tile_state;const SQChar *key;
    if(sq_gettop(v)!=2||SQ_FAILED(sq_getstring(v,2,&key))){sq_reseterror(v);return SQ_ERROR;}
    std::string name=key;
    if(name=="cols")sq_pushinteger(v,s.cols);else if(name=="rows")sq_pushinteger(v,s.rows);else if(name=="gridsize")sq_pushinteger(v,s.grid);else if(name=="numlayer")sq_pushinteger(v,s.layers.size());
    else return sq_throwerror(v,"index not found");
    return 1;
}catch(const std::exception &e){return sq_throwerror(v,e.what());}}
static SQInteger tile_map_set(HSQUIRRELVM v){return sq_throwerror(v,"can't set value");}
static void push_tile_map(HSQUIRRELVM v,const std::shared_ptr<probe_tilemap::State> &state,const std::shared_ptr<probe_canvas::TileImages> &images){
    auto &h=host(v);
    sq_newtable(v);
    if(!h.tile_delegate_ready){
        sq_newtable(v);sq_pushstring(v,"_get",-1);sq_newclosure(v,tile_map_get,0);sq_newslot(v,-3,SQFalse);
        sq_pushstring(v,"_set",-1);sq_newclosure(v,tile_map_set,0);sq_newslot(v,-3,SQFalse);
        sq_resetobject(&h.tile_delegate);sq_getstackobj(v,-1,&h.tile_delegate);sq_addref(v,&h.tile_delegate);h.tile_delegate_ready=true;
    }else sq_pushobject(v,h.tile_delegate);
    sq_setdelegate(v,-2);
    sq_pushstring(v,"layer",-1);push_tile_view(v,"tile_layers",state,images);sq_newslot(v,-3,SQFalse);
    sq_pushstring(v,"chip",-1);push_tile_view(v,"tile_chips",state,images);sq_newslot(v,-3,SQFalse);
}
static SQInteger tile_set(HSQUIRRELVM v){try{
    auto o=tile_view(v);const SQChar *key;SQInteger value;
    if(o->kind!="tile_chip"||sq_gettop(v)!=3||SQ_FAILED(sq_getstring(v,2,&key))||SQ_FAILED(sq_getinteger(v,3,&value)))throw std::runtime_error("tilemap property is read-only or requires an integer");
    int field=tile_property(key);if(field<0)throw std::runtime_error("unsupported tile chip setter");auto &chip=o->tile_state->chips.at(o->tile_index);chip.fields[field]=value;
    if(field>=1&&field<=4){for(int i=0;i<4;++i)chip.sprite.rect[i]=(float)chip.fields[i+1];chip.sprite.rect[4]=chip.sprite.rect[5]=0;}return 0;
}catch(const std::exception &e){return sq_throwerror(v,e.what());}}
static SQInteger tile_layer_len(HSQUIRRELVM v){try{auto o=tile_view(v);sq_pushinteger(v,o->tile_state->layers.size());return 1;}catch(const std::exception &e){return sq_throwerror(v,e.what());}}
static SQInteger tile_layer_get(HSQUIRRELVM v){try{auto o=tile_view(v);SQInteger x,y;if(sq_gettop(v)!=3||SQ_FAILED(sq_getinteger(v,2,&x))||SQ_FAILED(sq_getinteger(v,3,&y)))throw std::runtime_error("layer.get(x,y)");sq_pushinteger(v,o->tile_state->get(o->tile_index,x,y));return 1;}catch(const std::exception &e){return sq_throwerror(v,e.what());}}
static SQInteger tile_layer_put(HSQUIRRELVM v){try{auto o=tile_view(v);SQInteger x,y,id;if(sq_gettop(v)!=4||SQ_FAILED(sq_getinteger(v,2,&x))||SQ_FAILED(sq_getinteger(v,3,&y))||SQ_FAILED(sq_getinteger(v,4,&id)))throw std::runtime_error("layer.put(x,y,id)");o->tile_state->put(o->tile_index,x,y,(uint16_t)id);return 0;}catch(const std::exception &e){return sq_throwerror(v,e.what());}}
static SQInteger tile_layer_clear(HSQUIRRELVM v){try{auto o=tile_view(v);if(sq_gettop(v)!=1)throw std::runtime_error("layer.clear()");auto &cells=o->tile_state->layers.at(o->tile_index);std::fill(cells.begin(),cells.end(),65535);return 0;}catch(const std::exception &e){return sq_throwerror(v,e.what());}}
static SQInteger tile_layer_plot(HSQUIRRELVM v){try{
    auto o=tile_view(v);if(sq_gettop(v)!=2)throw std::runtime_error("layer.plot(canvas)");auto canvas=canvas_instance(v,2);if(!canvas)return SQ_ERROR;auto &s=*o->tile_state;
    for(int y=0;y<s.rows;++y)for(int x=0;x<s.cols;++x){int xx=x*s.grid,yy=y*s.grid;if(xx<s.active[0]||xx>s.active[2]||yy<s.active[1]||yy>s.active[3])continue;uint16_t id=s.get(o->tile_index,x,y);auto c=s.chips.find(id);if(c==s.chips.end())continue;
        auto &command=canvas->plot(o->tile_images->at(id));command.sprite=true;command.sprite_rect=c->second.sprite.rect;command.transform.translate={{(float)xx,(float)yy}};
        if(!c->second.sprite.animated)command.sprite_prepared=c->second.sprite.prepared;   // the chip's Sprite: first draw has no area
    }host(v).composition.chain.reset();return 0;
}catch(const std::exception &e){return sq_throwerror(v,e.what());}}
static probe_tilemap::Bytes tile_read(HSQUIRRELVM v,const char *name){
    std::string path=normalize(name);if(path.empty())throw std::runtime_error("invalid tilemap resource path");auto file=host(v).files.find(hash_path(path));if(file==host(v).files.end())throw std::runtime_error("tilemap resource not mounted: "+path);
    std::ifstream input(file->second,std::ios::binary);if(!input)throw std::runtime_error("tilemap resource cannot be opened");return probe_tilemap::Bytes(std::istreambuf_iterator<char>(input),{});
}
static SQInteger tile_restore(HSQUIRRELVM v){try{
    const SQChar *definition,*map;SQBool unused=SQFalse;SQInteger count=sq_gettop(v);if((count!=3&&count!=4)||SQ_FAILED(sq_getstring(v,2,&definition))||SQ_FAILED(sq_getstring(v,3,&map))||(count==4&&SQ_FAILED(sq_getbool(v,4,&unused))))throw std::runtime_error("_tilemap_restorefile(definition, map[, load_unused])");
    // Original RestoreFile wrapper 0f3f77a0 returns no value for a missing file.
    for(auto name:{definition,map})if(!host(v).files.count(hash_path(normalize(name)))){printf("TILEMAP missing %s native_null=true\n",name);return 0;}
    auto state=std::make_shared<probe_tilemap::State>(probe_tilemap::restore(tile_read(v,definition),tile_read(v,map),unused!=0));auto images=std::make_shared<probe_canvas::TileImages>();std::map<std::string,std::shared_ptr<ProbeSDL::Image>> cache;
    for(auto &entry:state->chips){const std::string &path=entry.second.sprite.path;auto image=cache.find(path);if(image==cache.end()){auto decoded=host(v).sdl->image(tile_read(v,path.c_str()));if(decoded->frames.size()!=1 && !entry.second.sprite.animated)throw std::runtime_error("multi-frame tile image without a Frameset");image=cache.emplace(path,std::move(decoded)).first;}images->emplace(entry.first,image->second);}
    printf("TILEMAP restored cols=%d rows=%d grid=%d layers=%u chips=%u textures=%u\n",state->cols,state->rows,state->grid,(unsigned)state->layers.size(),(unsigned)state->chips.size(),(unsigned)cache.size());push_tile_map(v,state,images);return 1;
}catch(const std::exception &e){return sq_throwerror(v,e.what());}}
static SQInteger tile_destroy(HSQUIRRELVM v){try{if(sq_gettop(v)!=2)throw std::runtime_error("_tilemap_destroy(map)");auto o=tile_view(v,2);o->tile_state->destroyed=true;o->tile_images->clear();return 0;}catch(const std::exception &e){return sq_throwerror(v,e.what());}}
static SQInteger tile_activearea(HSQUIRRELVM v){try{if(sq_gettop(v)!=6)throw std::runtime_error("_tilemap_set_activearea(map,x,y,width,height)");auto o=tile_view(v,2);SQInteger a[4];for(int i=0;i<4;++i)if(SQ_FAILED(sq_getinteger(v,i+3,a+i)))throw std::runtime_error("tilemap active area must be integers");o->tile_state->active={{a[0],a[1],(int32_t)((uint32_t)a[0]+(uint32_t)a[2]),(int32_t)((uint32_t)a[1]+(uint32_t)a[3])}};return 0;}catch(const std::exception &e){return sq_throwerror(v,e.what());}}
#endif
