# -*- coding: utf-8 -*-
"""Merge only headwear corrections into a fresh Unreal DataTable JSON export.

Usage:
  py merge_with_current_table.py "C:\\path\\Current_DT_TMOP_AppearanceAssets.json"

All non-headwear entries and existing per-hat transforms/material/colours are kept.
"""
from pathlib import Path
import sys, json, copy
HERE=Path(__file__).resolve().parent
SOURCE=HERE/'DT_TMOP_AppearanceAssets_Headwear_MaleFemale_UE58_UTF16.json'
DISABLED={'CAP_DARKBLUE_01','beanie2','BEANIE2_DOWN_BLACK_01'}

def read_json(path):
    p=Path(path)
    buf=p.read_bytes()
    if buf[:2] in (b'\xff\xfe',b'\xfe\xff'):
        return json.loads(buf.decode('utf-16'))
    return json.loads(buf.decode('utf-8-sig'))

def main(base_path):
    updated=read_json(SOURCE)
    base=read_json(base_path)
    base_names=[x['Name'] for x in base]
    if len(set(base_names)) != len(base_names):
        raise ValueError('Duplicate Name in current DataTable export — cannot safely merge')
    targets={x['Name']:x for x in updated if x['PartType']=='Headwear'}
    seen=set()
    changed=0
    for row in base:
        name=row['Name']
        if row.get('PartType')!='Headwear' or name not in targets:
            continue
        seen.add(name)
        wanted=targets[name]
        if row.get('AttachmentSocket')!='head':
            row['AttachmentSocket']='head';changed+=1
        if name in ('POLICE_HAT','ABAB_väktare_basker'):
            if row['Gender']!='Male':row['Gender']='Male';changed+=1
            row['SurfaceType']='PreserveCatalog'
        if name in DISABLED:
            row['SelectionWeight']=0.0
            if 'PendingAsset' not in row['Tags']:row['Tags'].append('PendingAsset')
    added=0
    for name,wanted in targets.items():
        if name in seen:continue
        base.append(copy.deepcopy(wanted));added+=1
    output=HERE/'DT_TMOP_AppearanceAssets_MERGED_Headwear_UTF16.json'
    output.write_text(json.dumps(base,ensure_ascii=False,indent='\t'),encoding='utf-16')
    print('Base rows:',len(base_names),'added hats:',added,'updated fields:',changed)
    print('OUTPUT:',output)
    print('If imported into Unreal, the final row count should be:',len(base))

if __name__=='__main__':
    if len(sys.argv)!=2:
        print('Usage: py merge_with_current_table.py "CURRENT_UNREAL_EXPORT.json"')
        sys.exit(1)
    try: main(sys.argv[1])
    except Exception as e:
        print('ERROR:',e);sys.exit(1)
