"""Integration test using the upstream databases; no third-party dependencies."""
import csv, pathlib, subprocess, sys, tempfile, math
root = pathlib.Path(__file__).resolve().parents[1]
exe = pathlib.Path(sys.argv[1]).resolve()
legacy = pathlib.Path(sys.argv[2]).resolve() if len(sys.argv)>2 else None
with tempfile.TemporaryDirectory() as d:
    p = pathlib.Path(d)
    cases = p/'cases.csv'
    original = (root/'examples/cases.csv').read_text()
    first = original.splitlines()[1]
    cases.write_text(original+'invalid,HP,-1,,,,600:1:g\n'+first.replace('reference_tp','repeat_tp')+'\n',encoding='utf-8')
    results, species, log = [p/x for x in ('results.csv','species.csv','log.txt')]
    run = subprocess.run([str(exe),str(root/'data/thermo.dat'),str(root/'data/propellant.dat'),str(cases),str(results),str(species),str(log)],capture_output=True,text=True)
    assert run.returncode==1,run.stderr
    with results.open() as f: rows=list(csv.DictReader(f))
    assert len(rows)==10,rows
    assert all(r['status']=='OK' for r in rows if r['case_id']!='invalid'),rows
    assert [r['status'] for r in rows if r['case_id']=='invalid']==['ERROR']
    def pick(id,station='chamber'): return next(r for r in rows if r['case_id']==id and r['station']==station)
    for key in ('T_K','P_atm','molar_mass_g_mol','H_kJ_kg','gamma'):
        assert pick('reference_tp')[key]==pick('repeat_tp')[key],key
    assert float(pick('reference_tp')['T_K'])==3000
    for mode in ('fr','eq'):
        r=pick('reference_'+mode,'exit');assert float(r['P_atm'])==1
        assert math.isclose(float(r['Ivac_m_s'])/9.80665,float(r['Ivac_s']),rel_tol=1e-10)
    with species.open() as f: sp=list(csv.DictReader(f))
    for r in rows:
        if r['status']=='OK':
            vals=[float(x['total_mole_fraction']) for x in sp if x['row']==r['row'] and x['station']==r['station']]
            assert math.isclose(sum(vals),1,rel_tol=1e-9),r
    if legacy:
        import shutil,re
        for name in ('thermo.dat','propellant.dat'): shutil.copy(root/'data'/name,p/name)
        for mode, extra in [('TP','+chamber_temperature 3000 k\n'),('HP',''),('EQ','+exit_pressure 1 atm\n')]:
            (p/'single.pro').write_text('Propellant\n+600 6.2012 m\n+618 7.7632 m\n\n'+mode+'\n+chamber_pressure 68.049 atm\n'+extra+'\n')
            run2=subprocess.run([str(legacy),'-f','single.pro','-o','single.txt'],cwd=p,capture_output=True,text=True)
            assert run2.returncode==0,run2.stderr
            report=(p/'single.txt').read_text()
            vals=re.search(r'Temperature \(K\)\s*:\s*(.+)',report).group(1).split()
            for i,st in enumerate(('chamber','throat','exit') if mode=='EQ' else ('chamber',)):
                assert abs(float(vals[i])-float(pick('reference_'+mode.lower(),st)['T_K']))<0.001,(mode,st,vals)
    print('PASS: 4 modes, invalid-row recovery, repeatability, species normalization, unit conversion'+(', legacy TP/HP/EQ temperature parity' if legacy else ''))
