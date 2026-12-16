// The original 60 state bins are retained. Extra inputs are continuous and bounded.
local net_eval=this.ae_infer;
local rd_trace=false,rd_mask=0,rd_scores="",wide_first=1;
local function rd_reset(){wide_first=1;}
local function features(p,e){
 local a=[],x=an(p,"x"),y=an(p,"y"),ex=an(e,"x"),ey=an(e,"y");
 local w=ar(::getroottable(),"world"),l=an(w,"left"),r=an(w,"right",1280);
 local t=an(w,"top"),b=an(w,"bottom",352);
 if(r<=l){l=0;r=1280;}
 if(b<=t){t=0;b=352;}
 local vx=an(p,"vx"),vy=an(p,"vy"),u=an(e,"vx"),v=an(e,"vy");
 // Geometry, approach velocities, and boundaries (20).
 a.extend([(ex-x)/512.0,(ey-y)/320.0,vx/16.0,vy/16.0,u/16.0,v/16.0,(u-vx)/24.0,(v-vy)/24.0,
  (x-l)/320.0,(r-x)/320.0,(y-t)/200.0,(b-y)/200.0,(ex-l)/320.0,(r-ex)/320.0,
  (ey-t)/200.0,(b-ey)/200.0,(x-l)/(r-l+0.0),(y-t)/(b-t+0.0),(r-l)/1280.0,(b-t)/480.0]);
 // Health, resources, control locks and attack progress (20).
 a.extend([an(p,"life")/100.0,an(e,"life")/(amax(1,an(e,"life_max"))+0.0),
  an(e,"life_max")/450.0,an(e,"baria_life")/8.0,an(p,"water_pre_charge")/(amax(1,an(p,"water_charge_max"))+0.0),
  an(p,"power_stock")/3.0,an(p,"power_charge")/500.0,an(p,"water_reload")/90.0,an(p,"dash_limit")/3.0,
  an(p,"invincible_time")/60.0,an(p,"graze_time")/30.0,an(e,"weak_time")/120.0,an(e,"invincible_time")/90.0,
  an(e,"com_count")/60.0,an(e,"com_val")/1000.0,an(e,"count")/120.0,an(p,"count")/60.0,
  ar(p,"enable_attack")==true?1:0,threat_score/8.0,guard_shots.len()/16.0]);
 local m=ar(e,"motion","");
 if(typeof m!="string")m="";
 foreach(part in ["attack","spell","suction","shoot","upper","dive","jump","laser","air","rush","2b","3a"])
  a.append(m.find(part)!=null?1:0);
 // Local danger at four cardinal offsets and the four diagonals (8).
 foreach(dir in [[1,0],[-1,0],[0,1],[0,-1],[1,1],[1,-1],[-1,1],[-1,-1]]){
  local fx=x+dir[0]*72,fy=y+dir[1]*72;
  local risk=fx<l+20||fx>r-20||fy<t+12||fy>b-12?1.0:0.0;
  foreach(q in guard_shots){
   local d=aa(q[0]+q[2]*12-fx)+aa(q[1]+q[3]*12-fy);
   if(d<q[4]+32)risk+=0.5;
  }
  a.append(risk);
 }
 // Six hazards closest to the player's predicted trajectory (36).
 local near=[],dist=[];
 foreach(q in guard_shots){
  local d=aa(q[0]-x+(q[2]-vx)*6)+aa(q[1]-y+(q[3]-vy)*6)-q[4];
  local i=0;while(i<dist.len() && dist[i]<=d)++i;
  if(i<6){near.insert(i,q);dist.insert(i,d);if(near.len()>6){near.pop();dist.pop();}}
 }
 foreach(q in near)a.extend([(q[0]-x)/320.0,(q[1]-y)/240.0,q[2]/20.0,q[3]/20.0,q[4]/100.0,q[5]?1:(q[6]?0.5:-0.5)]);
 while(a.len()<96)a.append(0.0);
 for(local i=0;i<a.len();i++)a[i]=amin(1.0,amax(-1.0,a[i]));
 return a;
}
local function choose(s,p,e){
 local options=[];
 rd_mask=0;
 for(local i=0;i<AE_PALETTE.len();i++)if(legal(i,p,e)){options.append(i);rd_mask=rd_mask|(1<<i);}
 local best=net_eval(@INDEX@,s,rd_mask,wide_first,features(p,e));
 wide_first=0;
 if(rand01()<AE_EPSILON)return options[amin(options.len()-1,(rand01()*options.len()).tointeger())];
 return best;
}
