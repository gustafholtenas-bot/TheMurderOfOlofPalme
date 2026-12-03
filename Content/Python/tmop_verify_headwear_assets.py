# -*- coding: utf-8 -*-
"""Read-only validation of imported hat Static Meshes. Writes a verified JSON copy.
Run from Unreal Python console after copying ZIP into project root:
 import sys,unreal
 sys.path.insert(0, unreal.Paths.project_content_dir()+'Python')
 import tmop_verify_headwear_assets as h
 h.run()
"""
import csv
import json
from pathlib import Path
import unreal

ASSET_DIR='/Game/TMOP/Appearance/Clothing/1986/Meshes/Headwear'
FILE='DT_TMOP_AppearanceAssets_Headwear_MaleFemale_UE58_UTF16.json'

def _get_project_root():
    return Path(unreal.Paths.project_dir()).resolve()

def _asset_name(path):
    return path.rsplit('/',1)[-1].split('.',1)[0].lower()

def run(filename=None):
    root=_get_project_root()
    source=root/(filename or ('DT_TMOP_AppearanceAssets_MERGED_Headwear_UTF16.json' if (root/'DT_TMOP_AppearanceAssets_MERGED_Headwear_UTF16.json').exists() else FILE))
    if not source.exists():
        raise RuntimeError('Cannot find '+str(source)+' — copy the package to project root first')
    rows=json.loads(source.read_text(encoding='utf-16'))
    paths=unreal.EditorAssetLibrary.list_assets(ASSET_DIR,recursive=False,include_folder=False)
    found={}
    for path in paths:
        obj=unreal.load_asset(path)
        if isinstance(obj,unreal.StaticMesh):
            found.setdefault(_asset_name(path),[]).append(obj.get_path_name())
    report=[]
    fixed=0
    missing=0
    missing_active=0
    for row in rows:
        if row.get('PartType')!='Headwear' or row.get('StaticMesh') in (None,'None',''):
            continue
        old=row['StaticMesh']
        name=_asset_name(old)
        actual=found.get(name,[])
        if len(actual)==1:
            new=actual[0]
            status='OK'
            if old!=new:
                row['StaticMesh']=new
                fixed+=1
                status='CORRECTED_ASSET_PATH'
        elif len(actual)==0:
            status='MISSING_IN_PROJECT'
            missing+=1
            if row.get('SelectionWeight',0)>0: missing_active+=1
        else:
            status='AMBIGUOUS_ASSET_NAMES'
            missing+=1
            if row.get('SelectionWeight',0)>0: missing_active+=1
        report.append({'CatalogId':row['CatalogId'],'Gender':row['Gender'],
                       'RequestedMesh':old,'ResolvedMesh':row['StaticMesh'],
                       'Status':status})
    output=root/'Saved'/'TMOP_Headwear_Verify'
    output.mkdir(parents=True,exist_ok=True)
    with (output/'Headwear_MeshValidation.csv').open('w',encoding='utf-8-sig',newline='') as f:
        writer=csv.DictWriter(f,fieldnames=['CatalogId','Gender','RequestedMesh','ResolvedMesh','Status'])
        writer.writeheader();writer.writerows(report)
    out=output/'DT_TMOP_AppearanceAssets_Headwear_VERIFIED_UTF16.json'
    out.write_text(json.dumps(rows,ensure_ascii=False,indent='\t'),encoding='utf-16')
    print('TMOP Headwear rows:',len(rows),'checked:',len(report),'mesh paths updated:',fixed,'unresolved:',missing,'active unresolved:',missing_active)
    print('Report:',output/'Headwear_MeshValidation.csv')
    print('Verified JSON:',out)
    if missing_active:
        print('WARNING: Active hat variants are missing. Check report before DataTable reimport.')
    elif missing:
        print('Only inactive legacy hat rows are missing; they are excluded from random selection.')
    return {'rows':len(rows),'fixed':fixed,'missing':missing,'report':str(output/'Headwear_MeshValidation.csv')}
