def blood_policy(src,role,stage,home):
    if role!='flandre' or stage!=6 or 'local AE_DIFFICULTY="hard";' not in src:
        return src
    def replace(anchor, value):
        nonlocal src
        if src.count(anchor)!=1:
            raise ValueError('unexpected Flandre template: '+anchor)
        src=src.replace(anchor,value)
    # During this phase the normal water penalty has the wrong sign.
    anchor='local function potential(p){'
    replace(anchor,'''local function blood_final(p,e){
    return aphase==4 && an(e,"life_max")==594 &&
        (ar(p,"final_mode",false)==true || ar(e,"motion","")=="invisible" ||
         ar(e,"motion","")=="final_attack_a" || ar(e,"motion","")=="final_attack_b");
}
local function potential(p,e=null){''')
    replace('local pot=potential(p),','local pot=potential(p,e),')
    replace('return (AE_ROLE=="flandre"?-wet:wet)*12.0',
            'return (blood_final(p,e)?80.0*wet:(AE_ROLE=="flandre"?-wet:wet)*12.0)')
    replace('local function legal(a,p,e){','local function legal(a,p,e){\n    if(blood_final(p,e))return a==2 || an(p,"life")>10;')
    replace('function frame(n){',(home/'flandre_blood.nut').read_text()+'\nfunction frame(n){')
    replace('else if(active)keys=option_keys(n,p,e,expert);',
            'else if(active && blood_final(p,e))keys=blood_keys(n,p,e,expert);\n    else if(active)keys=option_keys(n,p,e,expert);')
    return src


def blood_score(live, best):
    # A charged but unfired apple must never outscore a real 99 HP hit.
    for row in live:
        if row[14]!='flandre_stage6_hard_b' or int(row[6])!=594:
            continue
        blood=min(1.,max(0.,float(row[9])/max(1.,float(row[10]))))
        best=max(best,(int(row[4]),1.-float(row[5])/594+.003*float(row[7])+.085*blood))
    return best
