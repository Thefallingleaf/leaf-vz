import argparse, os, re
parser = argparse.ArgumentParser(description="Generate the 5077 text table")
parser.add_argument("strings", help="Path to the 5077 properties/LawnStrings.txt file")
P=parser.parse_args().strings
t=open(P,'rb').read().decode('utf-8-sig')
pairs=[]
for m in re.finditer(r'\[(ELSELECT_[A-Za-z0-9_]+)\]\s*\r?\n(.*?)(?=\r?\n\[|\Z)', t, re.S):
    key=m.group(1); val=m.group(2).strip()
    pairs.append(('['+key+']', val))
# add CLOSE_BUTTON
m=re.search(r'\[CLOSE_BUTTON\]\s*\r?\n(.*?)(?=\r?\n\[|\Z)', t, re.S)
if m: pairs.append(('[CLOSE_BUTTON]', m.group(1).strip()))
# LeafVZ: the manager only had 12 background entries in 5077.  These are
# LeafVZ additions; keep them in sync with mod_source/embedded/sbstrings.h.
pairs.append(('[ELSELECT_GROUND4]', 'Roof-6Rows'))
pairs.append(('[ELSELECT_GROUND5]', 'Moon-6Rows'))
pairs.append(('[ELSELECT_GROUND6]', 'Flood'))
pairs.append(('[ELSELECT_GROUND7]', 'Pool-Reversed'))
pairs.append(('[ELSELECT_GROUND8]', 'Mush Garden-6Rows'))
def esc(s):
    return '"'+s.replace('\\','\\\\').replace('"','\\"').replace('\r','\\r').replace('\n','\\n')+'"'
out=[]
out.append('/* 5077 Endless Edition localization keys (UI text) and English values. */')
out.append('struct SbTrEntry { const char* key; const char* val; };')
out.append('static const SbTrEntry kSbTrTable[] = {')
for k,v in pairs:
    out.append('    { '+esc(k)+', '+esc(v)+' },')
out.append('};')
out.append('static const int kSbTrTableCount = (int)(sizeof(kSbTrTable) / sizeof(kSbTrTable[0]));')
# constants
consts = {
 'kSbTitle': '[ELSELECT_TITLE]',
 'kSbSetName': '[ELSELECT_B_3]',
 'kSbSetBg': '[ELSELECT_S_0]',
 'kSbSetFlags': '[ELSELECT_S_C]',
 'kSbDefineSun': '[ELSELECT_S_11]',
 'kSbZombieList': '[ELSELECT_S_12]',
 'kSbMode1': '[ELSELECT_B_0]',
 'kSbMode2': '[ELSELECT_B_1]',
 'kSbMode3': '[ELSELECT_B_2]',
 'kSbCreate': '[ELSELECT_S_13]',
 'kSbInitGrave': '[ELSELECT_S_A]',
 'kSbFogable': '[ELSELECT_S_B]',
 'kSbMowers': '[ELSELECT_S_D]',
 'kSbRake': '[ELSELECT_S_E]',
 'kSbUnlim': '[ELSELECT_S_F]',
 'kSbDropGold': '[ELSELECT_S_10]',
 'kSbLoad': '[ELSELECT_LOAD]',
 'kSbLock': '[ELSELECT_LOCK]',
 'kSbUnlock': '[ELSELECT_UNLOCK]',
 'kSbRename': '[ELSELECT_RENAME]',
 'kSbDelete': '[ELSELECT_DELETE]',
 'kSbNewSave': '[ELSELECT_NEWSAVE]',
 'kSbClose': '[CLOSE_BUTTON]',
}
for name,key in consts.items():
    out.append('static const char* const '+name+' = '+esc(key)+';')
out.append('static const char* const kSbBgKeys[17] = {')
out.append('    "[ELSELECT_S_1]", "[ELSELECT_S_2]", "[ELSELECT_S_3]", "[ELSELECT_S_4]", "[ELSELECT_S_5]", "[ELSELECT_S_6]",')
out.append('    "[ELSELECT_S_7]", "[ELSELECT_S_8]", "[ELSELECT_S_9]", "[ELSELECT_GROUND1]", "[ELSELECT_GROUND2]", "[ELSELECT_GROUND3]",')
out.append('    "[ELSELECT_GROUND4]", "[ELSELECT_GROUND5]", "[ELSELECT_GROUND6]", "[ELSELECT_GROUND7]", "[ELSELECT_GROUND8]"')
out.append('};')
out.append('static const char* const kSbZombNames[33] = {')
zomb = [
 "Zombie                |", "Flag Zombie           |", "Conehead Zombie       |",
 "Buckethead Zombie     |", "Pole Vaulting Zombie  |", "Newspaper Zombie      |",
 "Screen Door Zombie    |", "Football Zombie       |", "Dancing Zombie        |",
 "Backup Dancer         |", "Ducky Tube Zombie     |", "Snorkel Zombie        |",
 "Zomboni               |", "Zombie Bobsled Team   |", "Dolphin Rider Zombie  |",
 "Jack-in-the-Box Zombie|", "Balloon Zombie        |", "Digger Zombie         |",
 "Pogo Zombie           |", "Zombie Yeti           |", "Bungee Zombie         |",
 "Ladder Zombie         |", "Catapult Zombie       |", "Gargantuar            |",
 "Imp                   |", "Dr. Zomboss           |", "Peashooter Zombie     |",
 "Wall-nut Zombie       |", "Jalapeno Zombie       |", "Gatling Zombie        |",
 "Squash Zombie         |", "Tall-nut Zombie       |", "Giga-gargantuar       |"
]
for i in range(0,33,3):
    out.append('    '+', '.join(esc(s) for s in zomb[i:i+3])+(',' if i+3<33 else ''))
out.append('};')
out_path = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'mod_source', 'embedded', 'sbstrings.h'))
open(out_path, 'w', encoding='utf-8').write('\n'.join(out)+'\n')
print('pairs',len(pairs)); print('\n'.join(out[:8])); print('...'); print('\n'.join(out[-8:]))
