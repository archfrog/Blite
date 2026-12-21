import re, glob, os, sys
os.chdir(sys.argv[1] if len(sys.argv) > 1 else 'src')
problems=[]
files=sorted(glob.glob('**/*.[ch]', recursive=True))
for f in files:
    if f.endswith(('unicode_tables.c','builtin_syntaxes.c','help_text.c')): continue
    text=open(f).read()
    text=re.sub(r'/\*.*?\*/', lambda m: '\n'*m.group(0).count('\n'), text, flags=re.S)
    text=re.sub(r'"(\\.|[^"\\\n])*"', '""', text)
    text=re.sub(r"'(\\.|[^'\\])'", "'x'", text)
    lines=text.split('\n')
    i=0
    while i < len(lines):
        s=lines[i].split('//')[0].strip()
        m=re.match(r'^(\}\s*)?(if|else if|for|while|switch|else|do)\b', s)
        if m and not s.startswith('#'):
            kw=m.group(2)
            # collect header until parentheses balance
            header=s; j=i
            if kw not in ('else','do'):
                while header.count('(')>header.count(')') and j+1<len(lines):
                    j+=1; header+=' '+lines[j].strip()
            # while(...) ; ending a do-while is fine
            if kw=='while' and header.rstrip().endswith(';') and s.startswith('}'):
                i=j+1; continue
            if kw=='else' and re.match(r'^(\}\s*)?else\s+if\b', s):
                pass
            if header.rstrip().endswith('{') or (j+1<len(lines) and lines[j+1].strip()!='{'):
                if not (kw=='while' and header.rstrip().endswith(';')):
                    problems.append(f'{f}:{i+1}: {lines[i].strip()}')
            i=j+1; continue
        i+=1
print('\n'.join(problems)); print(len(problems),'problems in',len(files),'files')
