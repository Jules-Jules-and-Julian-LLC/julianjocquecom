import re
t=open('/home/user/zeldaret/mm/src/code/z_scene_table.c').read()
flat=[];start={}
for m in re.finditer(r'static EntranceTableEntry(\*?) (\w+)\[\] = \{(.*?)\n\};',t,re.S):
    ptr,name,body=m.groups(); start[name]=len(flat)
    if ptr:
        for x in re.findall(r'(\w+),',body): flat.append(('PTR',x,name))
    else:
        for x in re.findall(r'\{\s*(-?\w+),\s*(\d+),\s*(0x[0-9A-Fa-f]+)\s*\}',body): flat.append((x[0],x[1],name))
tabs={n:[f[1] for f in flat[s:] if f[2]==n and f[0]=='PTR'] for n,s in start.items() if n.endswith('Table')}
def at(name,k):
    e=flat[start[name]+k]; return '%s %s'%(e[0],e[1]) + ('' if e[2]==name else '  <-- outside its array (%s)'%e[2])
print(len(flat),'entries')
print('Termina Field spawns with first-cycle layer 5:')
for i,a in enumerate(tabs['sTerminaFieldEntranceTable']):
    n=sum(1 for f in flat if f[2]==a); print(i,a,'layers',n,'->',at(a,5))
print('k=2 (index 0xFFF1) for town-side scenes:')
for T in tabs:
    if re.search(r'ClockTown|Observatory|Bomb|Trading|Curiosity|PostOffice|MilkBar|StockPot|Mayors|Swordsman|Lottery|Treasure|Honey|Shooting|DekuPlay|Laundry|ClockTower|Fairy|Grotto|TouristI',T):
        for i,a in enumerate(tabs[T]):
            print(T.replace('EntranceTable',''),i,'->',at(a,2))
