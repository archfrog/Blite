"""Checks the braces and the line width of Blite's C code (make style; astyle, with .astylerc, checks the rest of the layout).

The rule: a body of if, else, for, while and do that is a single statement on one line has no braces, and every other body has
them, each brace on a line of its own (Allman). In an if/else chain, when one branch needs braces, every branch has them. A body
never shares the line of its if, for or while, and a switch always has braces. No line is wider than 131 characters (not
bytes: "→" is one character), and neither is a line of the repository's Markdown files, apart from tables and code blocks,
which can't be wrapped, and the syntax folders, which are kept as their authors wrote them. In those Markdown files, no empty line
follows a heading (or a comment right below one).

    python3 tests/extra/cstyle.py [folder]      (src by default)
"""
import glob
import os
import re
import subprocess
import sys

GENERATED = ('unicode_tables.c', 'builtin_syntaxes.c', 'manual_files.c')
MAX_WIDTH = 131
HEADER = re.compile(r'(else\s+if|if|for|while|switch)\s*\(')


def code_only(text):
    """The text with comments, strings and characters blanked out, so that only the code's own characters count."""
    text = re.sub(r'/\*.*?\*/', lambda m: re.sub(r'[^\n]', ' ', m.group(0)), text, flags=re.S)
    text = re.sub(r'"(\\.|[^"\\\n])*"', lambda m: '"' + ' ' * (len(m.group(0)) - 2) + '"', text)
    return re.sub(r"'(\\.|[^'\\])'", "' '", text)


def indent(line):
    return len(line) - len(line.lstrip(' '))


class Checker:
    def __init__(self, path):
        self.path = path
        text = open(path, encoding='utf-8').read()
        self.lines = text.split('\n')
        self.code = code_only(text).split('\n')
        self.problems = []

    def report(self, index, text):
        self.problems.append('%s:%d: %s: %s' % (self.path, index + 1, text, self.code[index].strip()))

    def header_end(self, index):
        """The last line of the header starting at `index`, where its parentheses balance."""
        depth = 0
        while index < len(self.code):
            depth += self.code[index].count('(') - self.code[index].count(')')
            if depth <= 0:
                return index
            index += 1
        return index

    def body(self, header, last):
        """The body after a header's last line: (braced, first line, last line, lines inside), or None for a do-while's end."""
        base = indent(self.code[header])
        line = self.code[last]
        after = line[line.rfind(')') + 1:].strip() if ')' in line else line.strip()[len(line.strip().split()[0]):].strip()
        if after == ';' and line.strip().startswith('}'):
            return None
        if after not in ('', ):
            self.report(header, 'the body shares the line of its header' if after != '{' else 'the brace goes on a line of its own')
            return None
        first = last + 1
        if first >= len(self.code):
            return None
        if self.code[first].strip() == '{':
            end = first + 1
            while end < len(self.code) and not (self.code[end].strip().startswith('}') and indent(self.code[end]) == base):
                end += 1
            inside = [self.code[i] for i in range(first + 1, end) if self.lines[i].strip() != '']  # comment lines count
            return (True, first, end, inside)
        return (False, first, first, [self.code[first]])

    def single_line_statement(self, inside):
        return len(inside) == 1 and inside[0].rstrip().endswith(';') and not HEADER.match(inside[0].strip()) \
            and not inside[0].strip().startswith(('case ', 'default'))

    def check_chain(self, start):
        """An if with its else ifs and else: every branch braced or none, as the rule says."""
        branches = []
        index = start
        while True:
            body = self.body(index, self.header_end(index))
            if body is None:
                return
            branches.append((index, body))
            following = body[2] + 1
            if following >= len(self.code) or indent(self.code[following]) != indent(self.code[start]):
                break
            next_line = self.code[following].strip()
            if re.match(r'else\s+if\s*\(', next_line):
                index = following
                continue
            if next_line == 'else':
                else_body = self.body(following, following)
                if else_body is not None:
                    branches.append((following, else_body))
            break
        needs_braces = any(not self.single_line_statement(body[3]) for _, body in branches)
        for header, (braced, first, _, inside) in branches:
            if needs_braces and not braced:
                alone = self.single_line_statement(inside)
                self.report(header, 'another branch has braces, so this one needs them too' if alone else 'needs braces')
            elif not needs_braces and braced:
                self.report(header, 'a single statement on one line has no braces')

    def check(self):
        for index, line in enumerate(self.lines):
            if len(line) > MAX_WIDTH:
                self.problems.append('%s:%d: %d characters, more than %d' % (self.path, index + 1, len(line), MAX_WIDTH))
        for index, line in enumerate(self.code):
            text = line.strip()
            if text.startswith('#'):
                continue
            if re.match(r'(\}\s*)?(if|else)\b', text) and text.startswith('}'):
                self.report(index, 'the else goes on a line of its own')
            elif re.match(r'if\s*\(', text):
                self.check_chain(index)
            elif text.startswith('while') and text.endswith(';') and index > 0 and self.code[index - 1].strip() == '}':
                continue  # the end of a do-while
            elif re.match(r'(for|while|switch)\s*\(', text) or text == 'do':
                last = index if text == 'do' else self.header_end(index)
                body = self.body(index, last)
                if body is None:
                    continue
                braced, _, _, inside = body
                if text.startswith('switch') or text == 'do':
                    if not braced:
                        self.report(index, 'needs braces')
                elif braced and self.single_line_statement(inside):
                    self.report(index, 'a single statement on one line has no braces')
                elif not braced and not self.single_line_statement(inside):
                    self.report(index, 'needs braces')
            elif re.match(r'else\s*\S', text) and not re.match(r'else\s+if\b', text):
                self.report(index, 'the body shares the line of its else')
        return self.problems


def markdown_problems(top):
    """The lines too wide in the Markdown files under `top` (the repository's own, as git lists them)."""
    listed = subprocess.run(['git', '-C', top, 'ls-files', '*.md'], capture_output=True, text=True, check=True).stdout.split()
    problems = []
    for path in listed:
        if path.startswith(('nano-syntax/', 'more-syntax/')):
            continue
        in_code = False
        after_heading = False
        for number, line in enumerate(open(os.path.join(top, path), encoding='utf-8').read().split('\n'), 1):
            if line.startswith('```'):
                in_code = not in_code
            elif not in_code and not line.startswith(('    ', '|')) and len(line) > MAX_WIDTH:
                problems.append('%s:%d: %d characters, more than %d' % (path, number, len(line), MAX_WIDTH))
            if not in_code and after_heading and line.strip() == '':
                problems.append('%s:%d: an empty line after a heading' % (path, number))
            is_comment = line.startswith('<!--') and line.rstrip().endswith('-->')
            after_heading = not in_code and (re.match(r'#{1,6}( |$)', line) is not None or (after_heading and is_comment))
    return problems


def main():
    top = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
    os.chdir(sys.argv[1] if len(sys.argv) > 1 else 'src')
    files = sorted(path for path in glob.glob('**/*.[ch]', recursive=True) if os.path.basename(path) not in GENERATED)
    problems = []
    for path in files:
        problems += Checker(path).check()
    if len(sys.argv) <= 1 or os.path.abspath('.') == os.path.join(top, 'src'):
        problems += markdown_problems(top)
    print('\n'.join(problems))
    print(len(problems), 'problems in', len(files), 'files')
    sys.exit(1 if problems else 0)


main()
