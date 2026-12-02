"""CPROPEP Batch Desktop v0.3, GPL-2.0. Generic CSV job manager."""
import csv
import datetime
import itertools
import json
import math
import os
from pathlib import Path
import queue
import re
import shutil
import subprocess
import sys
import threading
import tkinter as tk
from tkinter import ttk, filedialog, messagebox

ROOT = Path(__file__).resolve().parents[1]
FIELDS = 'case_id,mode,pressure_atm,temperature_K,exit_type,exit_value,components'.split(',')
LIMIT = 100000
PREVIEW = 5000

def expand_grid(config):
    variables, template = config['variables'], config['template']
    if not isinstance(variables, dict) or any(not isinstance(v, list) or not v for v in variables.values()):
        raise ValueError('Variables must be nonempty lists.')
    if set(template) != set(FIELDS[1:]):
        raise ValueError('Template must contain all six fields except case_id.')
    count = math.prod(map(len, variables.values()))
    if count > LIMIT:
        raise ValueError(f'Maximum {LIMIT:,} cases per generated table.')
    result = []
    for i, values in enumerate(itertools.product(*variables.values()), 1):
        params = dict(zip(variables, values))
        row = [f'case_{i:06d}'] + [str(template[k]).format_map(params) for k in FIELDS[1:]]
        validate_line(row)
        result.append(row)
    return result

def validate_line(row):
    if len(row) != len(FIELDS) or any(any(c in v for c in ',"\r\n') for v in row):
        raise ValueError('Expected seven unquoted CSV fields; commas, quotes and newlines inside fields are unsupported.')
    if not re.fullmatch(r'[A-Za-z0-9_.-]+', row[0]):
        raise ValueError('Invalid case ID.')
    if len(','.join(row).encode('utf-8')) >= 16382:
        raise ValueError('Input row is too long.')

def load_cases(path):
    with Path(path).open(encoding='utf-8-sig') as f:
        if f.readline().strip() != ','.join(FIELDS):
            raise ValueError('Incorrect CSV header. Use the v0.2 seven-column format.')
        rows = []
        seen = set()
        for i, line in enumerate(f, 2):
            if not line.strip() or line.lstrip().startswith('#'):
                continue
            row = [s.strip() for s in line.rstrip('\r\n').split(',')]
            try:
                validate_line(row)
                if row[0] in seen: raise ValueError('Duplicate case ID.')
                seen.add(row[0])
            except ValueError as e:
                raise ValueError(f'Line {i}: {e}') from e
            rows.append(row)
        if not rows: raise ValueError('No cases.')
        return rows

def write_cases(path, rows):
    with Path(path).open('w', encoding='utf-8', newline='') as f:
        f.write(','.join(FIELDS)+'\n')
        for row in rows:
            validate_line(row)
            f.write(','.join(row)+'\n')

def allocate_run(parent):
    parent = Path(parent)
    parent.mkdir(parents=True, exist_ok=True)
    base = datetime.datetime.now().strftime('run_%Y%m%d_%H%M%S_%f')
    path = parent / base
    path.mkdir()
    return path

def get_command(exe, thermo, prop, run):
    return [str(Path(p).resolve()) for p in (exe,thermo,prop,run/'cases.csv',run/'results.csv',run/'species.csv',run/'diagnostics.log')]

def read_table(path, limit=PREVIEW):
    with Path(path).open(encoding='utf-8-sig', newline='', errors='replace') as f:
        r = csv.reader(f)
        headers = next(r, [])
        rows = list(itertools.islice(r, limit+1))
    return headers, rows[:limit], len(rows)>limit

class Table(ttk.Frame):
    def __init__(self, master):
        super().__init__(master)
        self.tree = ttk.Treeview(self, show='headings', selectmode='browse')
        sy=ttk.Scrollbar(self,orient='vertical',command=self.tree.yview)
        sx=ttk.Scrollbar(self,orient='horizontal',command=self.tree.xview)
        self.tree.configure(yscrollcommand=sy.set,xscrollcommand=sx.set)
        self.tree.grid(row=0,column=0,sticky='nsew'); sy.grid(row=0,column=1,sticky='ns'); sx.grid(row=1,column=0,sticky='ew')
        self.rowconfigure(0,weight=1); self.columnconfigure(0,weight=1)
    def show(self, fields, rows):
        self.tree.delete(*self.tree.get_children())
        ids=[f'c{i}' for i in range(len(fields))]
        self.tree.configure(columns=ids)
        for col, name in zip(ids,fields):
            self.tree.heading(col,text=name); self.tree.column(col,width=300 if name=='components' else max(105,min(200,12*len(name))),stretch=False)
        for row in rows: self.tree.insert('', 'end', values=row)

class Desktop(tk.Tk):
    def __init__(self):
        super().__init__(); self.title('CPROPEP Batch Desktop 0.3'); self.geometry('1150x750'); self.minsize(850,550)
        self.proc=None; self.busy=False; self.cancelled=False; self.events=queue.Queue(); self.run_dir=None; self.rows=[]; self.result_rows=[]; self.result_fields=[]
        self.protocol('WM_DELETE_WINDOW',self.close)
        exe=ROOT/'build'/'bin'/('cpropep_batch.exe' if os.name=='nt' else 'cpropep_batch')
        self.exe=tk.StringVar(value=str(exe)); self.thermo=tk.StringVar(value=str(ROOT/'data/thermo.dat')); self.prop=tk.StringVar(value=str(ROOT/'data/propellant.dat')); self.out=tk.StringVar(value=str(ROOT/'runs'))
        self.status=tk.StringVar(value='Ready — import a v0.2 CSV or generate a table.'); self.count=tk.StringVar(value='0 cases'); self.result_note=tk.StringVar(value='No results loaded.')
        outer=ttk.Frame(self,padding=14); outer.pack(fill='both',expand=True)
        ttk.Label(outer,text='CPROPEP  /  Batch Desktop',font=('TkDefaultFont',18,'bold')).pack(anchor='w',pady=(0,8))
        self.tabs=ttk.Notebook(outer); self.tabs.pack(fill='both',expand=True)
        setup=ttk.Frame(self.tabs,padding=12); cases=ttk.Frame(self.tabs,padding=12); grid=ttk.Frame(self.tabs,padding=12); results=ttk.Frame(self.tabs,padding=12); self.tabs.add(setup,text='01  Setup'); self.tabs.add(cases,text='02  Cases'); self.tabs.add(grid,text='03  Matrix template'); self.tabs.add(results,text='04  Results')
        setup.columnconfigure(1,weight=1)
        for i,(label,var,directory) in enumerate([('Batch executable',self.exe,False),('Thermodynamic database',self.thermo,False),('Material database',self.prop,False),('Run output folder',self.out,True)]):
            ttk.Label(setup,text=label).grid(row=i,column=0,sticky='w',pady=7); ttk.Entry(setup,textvariable=var).grid(row=i,column=1,sticky='ew',padx=10); ttk.Button(setup,text='Browse…',command=lambda v=var,d=directory:self.browse(v,d)).grid(row=i,column=2)
        ttk.Label(setup,text='The native v0.2 solver is unchanged. Each run is saved in its own folder.\nBuild the solver first if the executable does not exist.').grid(row=5,column=0,columnspan=3,sticky='w',pady=20)
        bar=ttk.Frame(cases); bar.pack(fill='x',pady=(0,8))
        ttk.Button(bar,text='Import CSV',command=self.import_csv).pack(side='left'); ttk.Button(bar,text='Save CSV as…',command=self.save_csv).pack(side='left',padx=5); ttk.Button(bar,text='Edit selected row',command=self.edit_row).pack(side='left',padx=5); ttk.Label(bar,textvariable=self.count).pack(side='right')
        self.case_table=Table(cases); self.case_table.pack(fill='both',expand=True)
        ttk.Label(grid,text='JSON matrix template: explicit variable lists and a seven-column CSV template.').pack(anchor='w')
        self.editor=tk.Text(grid,wrap='none',height=16,font=('TkFixedFont',11)); self.editor.pack(fill='both',expand=True,pady=8); self.editor.insert('1.0',(ROOT/'examples/grid.json').read_text())
        gbar=ttk.Frame(grid); gbar.pack(fill='x'); ttk.Button(gbar,text='Load JSON…',command=self.load_json).pack(side='left'); ttk.Button(gbar,text='Generate cases',command=self.generate).pack(side='left',padx=8)
        rbar=ttk.Frame(results); rbar.pack(fill='x',pady=(0,8)); self.kind=tk.StringVar(value='results.csv'); combo=ttk.Combobox(rbar,textvariable=self.kind,values=['results.csv','species.csv','diagnostics.log','process.log'],state='readonly',width=20); combo.pack(side='left'); combo.bind('<<ComboboxSelected>>',lambda _:self.show_result()); ttk.Button(rbar,text='Open previous run…',command=self.open_previous).pack(side='left',padx=6); ttk.Button(rbar,text='Open folder',command=self.open_folder).pack(side='left'); ttk.Label(rbar,textvariable=self.result_note).pack(side='right')
        self.result_table=Table(results); self.result_table.pack(fill='both',expand=True)
        self.log_view=tk.Text(results,wrap='word',height=18,state='disabled')
        foot=ttk.Frame(outer); foot.pack(fill='x',pady=(10,0)); self.run_button=ttk.Button(foot,text='Run batch',command=self.start); self.run_button.pack(side='left'); self.cancel_button=ttk.Button(foot,text='Cancel',command=self.cancel,state='disabled'); self.cancel_button.pack(side='left',padx=8); self.progress=ttk.Progressbar(foot,mode='indeterminate',length=120); self.progress.pack(side='left',padx=6); ttk.Label(foot,textvariable=self.status).pack(side='left',padx=8)
        self.after(100,self.poll)
    def browse(self,var,directory):
        p=filedialog.askdirectory() if directory else filedialog.askopenfilename();
        if p: var.set(p)
    def fail(self,e): messagebox.showerror('CPROPEP Batch',str(e),parent=self)
    def set_cases(self,rows):
        self.rows=rows; self.case_table.show(FIELDS,rows[:PREVIEW]); self.count.set(f'{len(rows):,} cases'+(f' • first {PREVIEW:,} shown' if len(rows)>PREVIEW else '')); self.tabs.select(1)
    def import_csv(self):
        p=filedialog.askopenfilename(filetypes=[('CSV','*.csv'),('All files','*')]);
        if p:
            try:self.set_cases(load_cases(p))
            except Exception as e:self.fail(e)
    def save_csv(self):
        if not self.rows:return self.fail('No cases to save.')
        p=filedialog.asksaveasfilename(defaultextension='.csv',filetypes=[('CSV','*.csv')]);
        if p:
            try:write_cases(p,self.rows)
            except Exception as e:self.fail(e)
    def edit_row(self):
        selected=self.case_table.tree.selection()
        if not selected:return self.fail('Select a case first.')
        i=self.case_table.tree.index(selected[0]); win=tk.Toplevel(self); win.title('Edit case'); win.transient(self); win.grab_set(); win.columnconfigure(1,weight=1)
        variables=[]
        for j,(name,value) in enumerate(zip(FIELDS,self.rows[i])):
            v=tk.StringVar(value=value);variables.append(v);ttk.Label(win,text=name).grid(row=j,column=0,padx=8,pady=5,sticky='w');ttk.Entry(win,textvariable=v,width=75).grid(row=j,column=1,padx=8,pady=5,sticky='ew')
        def save():
            try:
                row=[v.get().strip() for v in variables];validate_line(row)
                if any(r[0]==row[0] for j,r in enumerate(self.rows) if i!=j): raise ValueError('Duplicate case ID.')
                self.rows[i]=row;self.set_cases(self.rows);win.destroy()
            except Exception as e:self.fail(e)
        ttk.Button(win,text='Apply',command=save).grid(row=len(FIELDS),column=1,sticky='e',pady=10,padx=8)
    def load_json(self):
        p=filedialog.askopenfilename(filetypes=[('JSON','*.json')]);
        if p:
            try:self.editor.delete('1.0','end');self.editor.insert('1.0',Path(p).read_text(encoding='utf-8-sig'))
            except Exception as e:self.fail(e)
    def generate(self):
        try:self.set_cases(expand_grid(json.loads(self.editor.get('1.0','end'))))
        except Exception as e:self.fail(e)
    def start(self):
        if self.busy:return
        try:
            if not self.rows:raise ValueError('Import or generate cases first.')
            paths=[Path(v.get()).expanduser().resolve() for v in (self.exe,self.thermo,self.prop)]
            for p in paths:
                if not p.is_file():raise ValueError(f'File not found: {p}')
            run=allocate_run(self.out.get());write_cases(run/'cases.csv',self.rows)
            command=get_command(*paths,run)
            (run/'run.json').write_text(json.dumps({'command':command,'cases':len(self.rows),'started':datetime.datetime.now().isoformat()},indent=2),encoding='utf-8')
            with (run/'process.log').open('wb') as f:
                self.proc=subprocess.Popen(command,stdout=f,stderr=subprocess.STDOUT,cwd=run,creationflags=subprocess.CREATE_NO_WINDOW if os.name=='nt' else 0)
            self.run_dir=run;self.busy=True;self.cancelled=False;self.run_button.configure(state='disabled');self.cancel_button.configure(state='normal');self.progress.start(12);self.status.set(f'Running {len(self.rows):,} cases…')
            proc=self.proc
            threading.Thread(target=lambda:self.events.put(proc.wait()),daemon=True).start()
        except Exception as e:self.fail(e)
    def cancel(self):
        if self.proc and self.proc.poll() is None:
            self.cancelled=True;self.proc.terminate();self.status.set('Stopping…')
    def poll(self):
        try:rc=self.events.get_nowait()
        except queue.Empty:pass
        else:
            self.busy=False;self.proc=None;self.run_button.configure(state='normal');self.cancel_button.configure(state='disabled');self.progress.stop(); self.status.set('Cancelled — outputs may be incomplete' if self.cancelled else ('Finished — review diagnostics' if rc==0 else f'Finished with exit code {rc} — review logs'))
            self.kind.set('results.csv' if (self.run_dir/'results.csv').exists() else 'process.log');self.tabs.select(3);self.show_result()
        self.after(100,self.poll)
    def open_previous(self):
        if self.busy:return self.fail('Wait for the active run to finish or cancel it.')
        p=filedialog.askdirectory();
        if p:self.run_dir=Path(p);self.show_result()
    def open_folder(self):
        if not self.run_dir:return
        try:
            if os.name=='nt':os.startfile(str(self.run_dir))
            else:subprocess.Popen(['open' if sys.platform=='darwin' else 'xdg-open',str(self.run_dir)])
        except Exception as e:self.fail(e)
    def show_result(self):
        if not self.run_dir:return
        p=self.run_dir/self.kind.get()
        if not p.exists():self.result_note.set('File not available');self.result_table.show([],[]);self.log_view.pack_forget();self.result_table.pack(fill='both',expand=True);return
        try:
            if p.suffix=='.csv':
                fields,rows,more=read_table(p);self.log_view.pack_forget();self.result_table.pack(fill='both',expand=True);self.result_table.show(fields,rows);self.result_note.set(f'{len(rows):,} rows shown'+(' (preview limited)' if more else ''))
            else:
                self.result_table.pack_forget();self.log_view.pack(fill='both',expand=True);self.log_view.configure(state='normal');self.log_view.delete('1.0','end');
                with p.open(encoding='utf-8',errors='replace') as f:txt=f.read(250000);more=bool(f.read(1))
                self.log_view.insert('1.0',txt+('\n[Preview truncated; see file.]' if more else ''));self.log_view.configure(state='disabled');self.result_note.set(p.name)
        except Exception as e:self.fail(e)
    def close(self):
        if self.busy:
            if not messagebox.askyesno('Active job','Terminate the active job and close?',parent=self):return
            self.cancel()
        self.destroy()

if __name__=='__main__':
    Desktop().mainloop()
