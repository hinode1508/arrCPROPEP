"""Expand a JSON template and explicit variable lists into CPROPEP batch CSV."""
import argparse, csv, itertools, json, pathlib
FIELDS = ['case_id','mode','pressure_atm','temperature_K','exit_type','exit_value','components']
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('config',type=pathlib.Path)
p.add_argument('output',type=pathlib.Path)
a=p.parse_args()
cfg=json.loads(a.config.read_text(encoding='utf-8-sig'))
variables=cfg['variables']; template=cfg['template']
if set(template)!=set(FIELDS)-{'case_id'}: p.error('template must specify all six input fields')
if not isinstance(variables,dict) or any(not isinstance(v,list) or not v for v in variables.values()):p.error('variables must contain non-empty arrays')
count=0
with a.output.open('x',newline='',encoding='utf-8') as f:
    w=csv.DictWriter(f,fieldnames=FIELDS,lineterminator='\n');w.writeheader()
    for values in itertools.product(*variables.values()):
        params=dict(zip(variables,values));count+=1
        row={k:str(v).format_map(params) for k,v in template.items()}
        if any(any(c in v for c in ',"\r\n') for v in row.values()):p.error('unsupported character in expanded CSV field')
        w.writerow({'case_id':f'case_{count:06d}',**row})
print(f'Wrote {count} cases to {a.output}')
