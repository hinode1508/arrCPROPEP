import sys,tempfile,json,time,os
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'gui'))
from batch_gui import *
with tempfile.TemporaryDirectory() as d:
    p=Path(d)
    rows=expand_grid(json.loads((ROOT/'examples/grid.json').read_text()))
    assert len(rows)==3
    write_cases(p/'cases.csv',rows);assert load_cases(p/'cases.csv')==rows
    bad=p/'bad.csv';bad.write_text(','.join(FIELDS)+'\n'+','.join(rows[0])+'\n'+','.join(rows[0])+'\n')
    try:load_cases(bad)
    except ValueError:pass
    else:raise AssertionError('duplicate ID allowed')
    assert allocate_run(p)!=allocate_run(p)
    app=Desktop();app.withdraw();app.exe.set(sys.argv[1]);app.out.set(str(p));app.set_cases(load_cases(ROOT/'examples/cases.csv'));app.start()
    deadline=time.monotonic()+30
    while app.busy and time.monotonic()<deadline:app.update();time.sleep(.02)
    assert not app.busy
    assert (app.run_dir/'results.csv').exists()
    headers, results, more=read_table(app.run_dir/'results.csv');assert len(results)==8 and not more
    assert all(r[headers.index('status')]=='OK' for r in results)
    app.kind.set('species.csv');app.show_result();assert len(app.result_table.tree.get_children())>0
    app.kind.set('diagnostics.log');app.show_result();assert 'row' in app.log_view.get('1.0','end')
    app.destroy()
print('PASS: grid expansion, CSV roundtrip, duplicate validation, unique run folders, real GUI batch and result/log display')
