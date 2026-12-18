// Only the Hard blood finale. All actions are ordinary pad inputs.
local blood_bar=-1,blood_lane=0,blood_delay=0,blood_full=-1,blood_offset=0;
local function blood_keys(n,p,e,expert){
 local x=an(p,"x"),hp=an(e,"life"),gauge=an(p,"water_pre_charge");
 local full=an(p,"water_charge_max",1000),clock=an(e,"count");
 if(hp!=blood_bar){
  blood_bar=hp;blood_full=-1;
  // Commit to a lane through a graze chain. The six choices vary spacing
  // and timing, not melee attacks against the invulnerable background boss.
  blood_lane=480;blood_delay=0;blood_offset=0;
  if(hp>=396){
   blood_lane=hp==396?520:487.5;
  }else if(hp==99){
   blood_lane=465;blood_offset=6;
  }else if(hp==198){
   blood_lane=477;
  }else if(hp==297){
   blood_lane=516;blood_offset=6;blood_delay=0;
  }
  // With a spare hit the network can explore nearby lanes and charge times.
  // At 10 HP only the tested option is legal.
  if(an(p,"life")>10){
   blood_lane+=[0,-12,0,12,-24,24][expert];
   blood_delay=[26,0,0,0,13,39][expert];
   if(expert==4)blood_offset=6;
  }
 }
 if(!ar(p,"final_mode",false)){
  if(x>487.5)return ["LEFT"];
  if(x<481.5)return ["RIGHT"];
  return [];
 }
 local align=(hp==396 && clock>=64 && clock<118) ||
             (hp==297 && clock>=2704 && clock<2750) ||
             (hp==198 && clock>=20 && clock<100) ||
             (hp==99 && clock>=3620 && clock<3680);
 if(align && gauge<120 && aa(x-blood_lane)>2)
  return x>blood_lane?["LEFT"]:["RIGHT"];
 if(gauge>=full && full>0){
  if(blood_full<0)blood_full=n;
  if(n-blood_full>=blood_delay)return ["C"];
 }else blood_full=-1;
 // The cast has to finish before we begin the next absorption cycle.
 if(ar(p,"motion","")=="spell_b2" && an(p,"count")>=300)
  return an(p,"count")<600?["C"]:[];
 return (n+blood_offset)%13<10?["C"]:[];
}
