local function late_danger(p,e){
 local m=ar(e,"motion",""),dx=an(e,"x")-an(p,"x"),dy=an(e,"y")-an(p,"y");
 local danger=(AE_ROLE=="toutetu" && aphase==2 && (m=="jump_rise" || m=="jump_fall" || m=="roll" || m=="stump" || m=="attack_assult")) ||
 (AE_ROLE=="reimu" && aphase==3 && (m=="spell_a" || m=="attack_pose3loop"));
 return danger && an(e,"weak_time")<=0 && aa(dx)<210 && aa(dy)<320;
}
