local function getv(o,k,f=null){try{return o[k];}catch(err){return f;}}
local previous="";
function frame(n){
 local root=::getroottable(),c=getv(getv(root,"scene"),"contents");
 local s=getv(c,"story_event"),ses=getv(getv(root,"lib"),"session_data");
 if(getv(s,"player_char")!="@ROLE@")return null;
 local ev=getv(s,"event_id","-"),ct=getv(ses,"continue_count",0);
 local obj=getv(getv(c,"battle_stage"),"obj"),p=getv(obj,"player"),e=getv(obj,"enemy");
 local hp=getv(p,"life",-1),eh=getv(e,"life",-1),mx=getv(e,"life_max",0);
 local key=ev+" "+ct+" "+getv(ses,"difficulty_name","-")+" "+hp+" "+eh+" "+mx;
 if(previous==key)return null;
 previous=key;
 return ["@STAGE7 CHECK "+key+" "+getv(s,"scene_id",-1)];
}
