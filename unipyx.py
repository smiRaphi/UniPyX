import os
if __name__ == '__main__':
    print('UniPyX')
    from sys import argv,exit

    if argv[1:] == ['-clean']:
        os.chdir(os.path.dirname(os.path.abspath(__file__)))

        import re
        from shutil import rmtree
        assert os.path.exists('.gitignore'),".gitignore does not exist"

        nr = re.findall(r'!/bin/([^\n]+\.\w+|[^\n/\\]+(?=/\*))',open('.gitignore',encoding='utf-8').read()) + ['prodkeys/dev.keys']
        for x in os.listdir('bin'):
            if x in nr: continue
            p = 'bin/' + x
            if os.path.isfile(p): os.remove(p)
            elif os.path.isdir(p):
                for y in os.listdir(p):
                    tp = x + '/' + y
                    if tp in nr: continue
                    if os.path.isfile(p + '/' + y):
                        os.chmod(p + '/' + y,128)
                        os.remove(p + '/' + y)
                    else: rmtree(p + '/' + y)
                if not os.listdir(p): os.rmdir(p)

        exit()
    elif argv[1] == '-pip' and not any('/' in x or '\\' in x or ':' in x for x in argv[2:]):
        os.chdir(os.path.dirname(os.path.abspath(__file__)))

        from time import time
        from lib.dldb import DLDB,pip
        db = DLDB()

        pl = []
        pn = []
        dl = []
        if len(argv) > 2:
            for x in argv[2:]:
                if 'dl' in db.pdb[x]: dl.append(x)
                else:
                    pn.append(x)
                    pl.append(db.pdb[x]['pip'])
        else:
            for x,y in db.pdb.items():
                if y.get('old'): continue
                if 'dl' in y: dl.append(x)
                else:
                    pn.append(x)
                    pl.append(y['pip'])
        if pl:
            print('Downloading:')
            print(', '.join(pn))
            pip(*pl,error=True)
            t = int(time())
            for n in pn: db.udb[n] = t

        for x in dl: db.pip(x)
        db.save()
        exit()

    scan = '-os' in argv
    if scan: argv.remove('-os')

    inp = argv[1]
    url = '://' in inp or ':' in inp[2:8]
    if not url:
        inp = os.path.abspath(inp)
        assert os.path.exists(inp),'Input file does not exist'

    if len(argv) > 2: out = os.path.abspath(argv[2])
    else:
        out = bout = 'output' if url else os.path.splitext(inp)[0]
        c = 1
        while os.path.exists(out): out = bout + '_' + str(c);c += 1

    os.chdir(os.path.dirname(os.path.abspath(__file__)))

    if scan:
        from lib.main import analyze
        ts,rts,t = analyze(inp,raw=True)

        print(inp)
        print('Data type:',t)
        print('Processed:')
        for x in ts: print(x)
        print()
        print('Raw:')
        for x in sorted(set(rts)): print(x)
    else:
        from lib.main import main_extract as extract
        ts = []
        for x in argv[3:]:
            if x.startswith('-T'): ts.append(x[2:])
        extract(inp,out,ts=ts or None,quiet=False,rs=True)
else:
    os.chdir(os.path.dirname(os.path.abspath(__file__)))
    from lib.main import analyze,main_extract as extract,extract as sub_extract
