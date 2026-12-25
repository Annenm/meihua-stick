"""用天文计算生成农历表 core/lunar_table.h（北京时间，定朔定气，无中气置闰）。
需要: pip install ephem ；对照: pip install lunardate（可选）"""
import ephem, math, datetime as D, sys, os
Y0, Y1 = 2025, 2060                       # 农历年范围（含）
TZ = 8/24
def bj(e): return (D.datetime(1899,12,31,12)+D.timedelta(days=float(e)+TZ))
def newmoons(a,b):
    t=ephem.Date(a); out=[]
    while True:
        t=ephem.next_new_moon(t)
        if t>ephem.Date(b): return out
        out.append(bj(t)); t=ephem.Date(t+1)
def sunlon(e):
    s=ephem.Sun(ephem.Date(e)); return math.degrees(float(ephem.Ecliptic(s,epoch=ephem.Date(e)).lon))%360
def zhongqi(y):                           # 从 y 年春分前算起一年里的 12 个中气
    out=[]; t=float(ephem.Date(f'{y}/1/1'))
    for k in range(12):
        tgt=(300+30*k)%360                # 大寒=300°
        a=t+ k*30.0; b=a+60
        f=lambda x:((sunlon(x)-tgt+180)%360)-180
        lo=a
        while not(f(lo)<=0<f(lo+1)): lo+=1
        hi=lo+1
        for _ in range(40):
            m=(lo+hi)/2
            if f(m)>0: hi=m
            else: lo=m
        out.append((bj(hi).date(),tgt))
    return out
nm=newmoons(f'{Y0-1}/10/1',f'{Y1+2}/3/1'); days=[n.date() for n in nm]
zq=[z for y in range(Y0-1,Y1+3) for z in zhongqi(y)]
def z_in(a,b): return [t for d,t in zq if a<=d<b]
months=[]                                 # (起始日, 天数, 月号, 闰)
ws=[i for i in range(len(days)-1) if 270 in z_in(days[i],days[i+1])]   # 含冬至的月 = 十一月
for a,b in zip(ws,ws[1:]):
    n=b-a; num=11; leap_done=False
    for i in range(a,b):
        leap = (n==13 and not leap_done and i>a and not z_in(days[i],days[i+1]))
        if leap: leap_done=True
        elif i>a: num=num%12+1
        months.append((days[i],(days[i+1]-days[i]).days,num,leap))
out=[]; tab={}
for y in range(Y0,Y1+1):
    k=next(i for i,m in enumerate(months) if m[2]==1 and not m[3] and m[0].year==y)
    e=next(i for i,m in enumerate(months) if m[2]==1 and not m[3] and m[0].year==y+1)
    ms=months[k:e]; bits=sum(1<<i for i,m in enumerate(ms) if m[1]==30); leap=next((m[2] for m in ms if m[3]),0)
    assert len(ms)==12+(leap>0) and all(m[1] in(29,30) for m in ms)
    doy=(ms[0][0]-D.date(y,1,1)).days; assert doy<64
    out.append((y,(doy<<17)|(leap<<13)|bits,ms[0][0],leap)); tab[y]=ms
closest=min(((min(n.hour*60+n.minute,1440-n.hour*60-n.minute)),n) for n in nm)
path=os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','core','lunar_table.h')
with open(path,'w',encoding='utf-8',newline='\n') as f:
    f.write('/* 由 tests/gen_lunar.py 生成，不要手改。\n * 每年一项：bit17-22 正月初一距公历 1 月 1 日的天数；bit13-16 闰月月号（0 = 无）；\n * bit0-12 各月大小（1 = 30 天，按先后顺序，闰月紧跟在本月之后） */\n')
    f.write(f'#define LUNAR_Y0 {Y0}\n#define LUNAR_Y1 {Y1}\nstatic const uint32_t lunar_tab[LUNAR_Y1 - LUNAR_Y0 + 1] = {{\n')
    for y,v,d,l in out: f.write(f'    0x{v:06X}, /* {y} 春节 {d:%m-%d}{f" 闰{l}月" if l else ""} */\n')
    f.write('};\n')
print('写出',len(out),'年；2027 春节',next(d for y,_,d,_ in out if y==2027),'；最接近午夜的朔',closest)
if len(sys.argv)>1:                       # 导出逐日对照表
    with open(sys.argv[1],'w') as f:
        for y in tab:
            for s,n,m,l in tab[y]:
                for i in range(n): f.write(f'{s+D.timedelta(days=i)} {y} {m} {i+1} {int(l)}\n')
    try:
        import lunardate; bad=[]
        for l in open(sys.argv[1]):
            d,y,m,dd,lp=l.split(); q=lunardate.LunarDate.fromSolarDate(*map(int,d.split('-')))
            if (q.year,q.month,q.day,int(bool(q.isLeapMonth)))!=(int(y),int(m),int(dd),int(lp)): bad.append(l.strip())
        print('与 lunardate 不一致',len(bad),bad[:3],bad[-1:])
    except Exception as e: print('lunardate 对照未完成:',repr(e))
