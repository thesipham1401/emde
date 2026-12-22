"""Runs tc3xx_dump.cmm without TRACE32, on a fake chip.

This is NOT TRACE32. It knows only the commands and functions that the script uses, written from the Lauterbach manuals, and
it stops on everything else. It proves the logic of the script and which addresses it reads. It cannot prove that a real
TRACE32 accepts every line.
"""
import fnmatch
import pathlib
import re


class ScriptError(Exception):
    """A mistake in the script: the test must fail."""


class TargetError(Exception):
    """An error that ON ERROR would catch in TRACE32, for example a bus error."""


class Num(int):
    """An integer that remembers whether it prints as decimal (12.) or hex (0xC)."""
    dec = False

    def text(self):
        return f'{int(self)}.' if self.dec else f'0x{int(self):X}'


def num(value, dec=False):
    n = Num(value)
    n.dec = dec
    return n


def to_text(v):
    if isinstance(v, bool):
        return 'TRUE()' if v else 'FALSE()'
    return v.text() if isinstance(v, Num) else v


TOKEN = re.compile(r'(?P<str>"[^"]*")|(?P<hex>0x[0-9A-Fa-f]+)|(?P<dec>\d+\.)|(?P<bare>\d+)|(?P<func>[A-Za-z][\w.]*\()|'
                   r'(?P<addr>ED:)|(?P<op>\|\||&&|==|!=|<=|>=|[-+*&|<>()!,])')
# binary operators from the PowerView User's Guide, "Operator Precedence": comparisons bind tighter than a binary AND
LEVELS = [['||'], ['&&'], ['|'], ['&'], ['==', '!=', '<', '>', '<=', '>='], ['+', '-'], ['*']]
RAW_ARGUMENT = ('Register', 'sYmbol.EXIST', 'Var.RANGE')     # these take a name, not an expression


class Expression:
    def __init__(self, text, functions):
        if re.search(r'\s', re.sub(r'"[^"]*"', '', text)):
            raise ScriptError(f'white space separates parameters in PRACTICE: {text}')
        self.functions, self.tokens, i = functions, [], 0
        while i < len(text):
            m = TOKEN.match(text, i)
            if not m:
                raise ScriptError(f'cannot read "{text[i:]}" in {text}')
            if m.lastgroup == 'bare':
                raise ScriptError(f'number without 0x or a final dot: {text}')
            i = m.end()
            if m.lastgroup == 'func' and m[0][:-1] in RAW_ARGUMENT:
                end = text.index(')', i)
                self.tokens.append(('raw', (m[0][:-1], text[i:end])))
                i = end + 1
            else:
                self.tokens.append((m.lastgroup, m[0]))
        self.pos = 0
        self.value = self.binary(0)
        if self.pos != len(self.tokens):
            raise ScriptError(f'text after the end of the expression: {text}')

    def peek(self):
        return self.tokens[self.pos] if self.pos < len(self.tokens) else (None, None)

    def take(self, expected=None):
        kind, text = self.peek()
        if kind is None or (expected and text != expected):
            raise ScriptError(f'expected {expected}, found {text}')
        self.pos += 1
        return kind, text

    def binary(self, level):
        if level == len(LEVELS):
            return self.unary()
        left = self.binary(level + 1)
        while self.peek()[0] == 'op' and self.peek()[1] in LEVELS[level]:
            op = self.take()[1]
            left = self.apply(op, left, self.binary(level + 1))
        return left

    @staticmethod
    def apply(op, a, b):
        if type(a) is not type(b):
            raise ScriptError(f'{a!r} {op} {b!r}: different types')
        if op in ('||', '&&'):
            if not isinstance(a, bool):
                raise ScriptError(f'{op} needs booleans')
            return (a or b) if op == '||' else (a and b)
        if op in ('==', '!='):
            return (a == b) == (op == '==')
        if isinstance(a, str) and op == '+':
            return a + b
        if not isinstance(a, Num):
            raise ScriptError(f'{op} needs numbers')
        if op in ('<', '>', '<=', '>='):
            return {'<': a < b, '>': a > b, '<=': a <= b, '>=': a >= b}[op]
        result = {'+': int(a) + int(b), '-': int(a) - int(b), '*': int(a) * int(b), '&': int(a) & int(b), '|': int(a) | int(b)}[op]
        return num(result, a.dec and b.dec)

    def unary(self):
        kind, text = self.take()
        if text == '!':
            value = self.unary()
            if not isinstance(value, bool):
                raise ScriptError('! needs a boolean')
            return not value
        if text == '(':
            value = self.binary(0)
            self.take(')')
            return value
        if kind == 'str':
            return text[1:-1]
        if kind == 'hex':
            return num(int(text, 16))
        if kind == 'dec':
            return num(int(text[:-1]), True)
        if kind == 'raw':
            return self.functions(text[0], [text[1]])
        if kind == 'addr':
            return ('ED', self.unary())
        if kind == 'func':
            args = []
            while self.peek()[1] != ')':
                args.append(self.binary(0))
                if self.peek()[1] == ',':
                    self.take()
            self.take(')')
            return self.functions(text[:-1], args)
        raise ScriptError(f'unexpected {text}')


class Return(Exception):
    pass


class EndDo(Exception):
    pass


class Practice:
    """target: see FakeChip in test_t32_dump.py"""

    def __init__(self, path, target, files):
        self.target, self.files = target, files              # files: name -> list of lines, or bytes
        self.printed, self.open, self.error = [], None, False
        self.lines = []
        for raw in pathlib.Path(path).read_text(encoding='ascii').split('\n'):
            if len(raw) > 200:
                raise ScriptError('line too long')
            if raw.rstrip().endswith('\\'):
                raise ScriptError('a final backslash continues the line')
            quoted = re.sub(r'"[^"]*"', lambda m: 'x' * len(m[0]), raw)
            if '"' in quoted:
                raise ScriptError(f'open string: {raw}')
            cut = quoted.find(';')
            self.lines.append((raw if cut < 0 else raw[:cut]).rstrip())
        self.labels = {}
        for i, line in enumerate(self.lines):
            m = re.match(r'([A-Za-z]\w*):$', line)
            if m:
                if m[1] in self.labels:
                    raise ScriptError(f'label twice: {m[1]}')
                self.labels[m[1]] = i
        # scopes: list of {'macros': {name: value}, 'private': set, 'call': True where a subroutine starts, 'on_error': bool}
        self.scopes = [self.scope(True)]

    @staticmethod
    def scope(call=False):
        return {'macros': {}, 'private': set(), 'call': call, 'on_error': False}

    # ------------------------------------------------------------ macros
    def find(self, name):
        same_call = True
        for s in reversed(self.scopes):
            if name in s['macros'] and (same_call or name not in s['private']):
                return s
            same_call = same_call and not s['call']
        return None

    def expand(self, text):
        def value(m):
            name = m[1] or m[2]
            s = self.find(name)
            if s is None or s['macros'][name] is None:
                raise ScriptError(f'macro &{name} has no value here: {text}')
            return s['macros'][name]
        return re.sub(r'&(?:\((\w+)\)|([A-Za-z_]\w*))', value, text)

    def assign(self, name, value):
        s = self.find(name)
        if s is None:
            raise ScriptError(f'macro &{name} is not declared here')
        s['macros'][name] = value

    # --------------------------------------------------------- functions
    def evaluate(self, text):
        return Expression(text, self.function).value

    def function(self, name, args):
        t = self.target
        if name == 'Data.Long':
            if not isinstance(args[0], tuple):
                raise ScriptError('Data.Long() needs an access class such as ED:')
            return num(t.read(int(args[0][1])))
        if name == 'Register':
            return num(t.register(args[0]))
        if name == 'CPUIS':
            return fnmatch.fnmatchcase(t.cpu.upper(), args[0].upper())
        if name == 'FILE.EXIST':
            return args[0] in self.files
        if name == 'FORMAT.HEX':
            return f'{int(args[1]):0{int(args[0])}X}'
        if name == 'FORMAT.Decimal':
            return f'{int(args[1]):>{int(args[0])}d}'
        if name == 'sYmbol.EXIST':
            return args[0] in t.symbols
        simple = {'SYStem.Up': t.up, 'STATE.RUN': t.running, 'SYStem.CPU': t.cpu, 'ERROR.OCCURRED': self.error, 'TRUE': True,
                  'FALSE': False, 'DATE.DATE': '22. Dec 2026', 'DATE.TIME': '10:15:00', 'CORE': '0.',
                  'OS.PresentWorkingDirectory': 'C:\\T32'}
        if name in simple and not args:
            return simple[name]
        raise ScriptError(f'unknown function {name}()')

    # ---------------------------------------------------------- commands
    def run(self):
        try:
            self.block(0, len(self.lines))
            raise ScriptError('the script does not end with ENDDO')
        except EndDo:
            if self.open:
                raise ScriptError('file not closed')

    def next_statement(self, i, end):
        """-> (first line, line after the statement); a block counts as one statement."""
        while i < end and (not self.lines[i].strip() or re.match(r'\w+:$', self.lines[i])):
            i += 1
        if i >= end:
            return None
        if self.lines[i].strip() != '(':
            return i, i + 1
        depth = 0
        for j in range(i, end):
            depth += {'(': 1, ')': -1}.get(self.lines[j].strip(), 0)
            if depth == 0:
                return i, j + 1
        raise ScriptError(f'block without end, line {i + 1}')

    def statement(self, first, after):
        if self.lines[first].strip() == '(':
            self.scopes.append(self.scope())
            depth = len(self.scopes)
            try:
                self.block(first + 1, after - 1)
            finally:
                del self.scopes[depth - 1:]
        else:
            self.guarded(self.lines[first].strip(), first)

    def guarded(self, line, number):
        try:
            self.command(line)
        except TargetError:
            self.error = True
            if not self.on_error():
                raise ScriptError(f'line {number + 1} stops the script with an error: {line}')
        except ScriptError as e:
            raise ScriptError(f'line {number + 1}: {e}') from None

    def on_error(self):
        return any(s['on_error'] for s in self.scopes)

    def block(self, i, end):
        while True:
            found = self.next_statement(i, end)
            if not found:
                return
            first, i = found
            line = self.lines[first].strip()
            m = re.match(r'(IF|WHILE)\s+(.*)$', line)
            if not m:
                if line == 'ELSE':
                    raise ScriptError(f'line {first + 1}: ELSE without IF')
                self.statement(first, i)
                continue
            body = self.next_statement(i, end)
            i = body[1]
            if m[1] == 'WHILE':
                for _ in range(2000):
                    if not self.condition(m[2], first):
                        break
                    self.statement(*body)
                else:
                    raise ScriptError(f'line {first + 1}: endless loop')
                continue
            truth = self.condition(m[2], first)
            if truth:
                self.statement(*body)
            follow = self.next_statement(i, end)
            if follow and self.lines[follow[0]].strip() == 'ELSE':
                other = self.next_statement(follow[1], end)
                i = other[1]
                if not truth:
                    self.statement(*other)

    def condition(self, text, number):
        try:
            value = self.evaluate(self.expand(text))
        except ScriptError as e:
            raise ScriptError(f'line {number + 1}: {e}') from None
        if not isinstance(value, bool):
            raise ScriptError(f'line {number + 1}: condition is not a boolean')
        return value

    @staticmethod
    def strings(text):
        """Parameters that are all quoted strings."""
        if not re.fullmatch(r'(\s*"[^"]*")*\s*', text):
            raise ScriptError(f'parameters must be quoted: {text}')
        return re.findall(r'"([^"]*)"', text)

    def command(self, line):
        m = re.match(r'&(\w+)=(.*)$', line)
        if m:
            self.assign(m[1], to_text(self.evaluate(self.expand(m[2]))))
            return
        word, _, rest = line.partition(' ')
        rest = rest.strip()
        if word in ('LOCAL', 'PRIVATE'):
            for name in re.findall(r'&(\w+)', rest):
                self.scopes[-1]['macros'][name] = None
                if word == 'PRIVATE':
                    self.scopes[-1]['private'].add(name)
        elif word == 'PARAMETERS':
            names = re.findall(r'&(\w+)', rest)
            if len(names) != len(self.arguments):
                raise ScriptError(f'{len(self.arguments)} arguments for {names}')
            for name, value in zip(names, self.arguments):
                if self.find(name):
                    raise ScriptError(f'&{name} is also a macro of the caller')
                self.scopes[-1]['macros'][name] = value
                self.scopes[-1]['private'].add(name)
        elif word == 'GOSUB':
            label, _, args = self.expand(rest).partition(' ')
            if label not in self.labels:
                raise ScriptError(f'no label {label}')
            self.arguments = self.strings(args)
            self.scopes.append(self.scope(True))
            depth = len(self.scopes)
            try:
                self.block(self.labels[label] + 1, len(self.lines))
                raise ScriptError(f'{label} has no RETURN')
            except Return:
                pass
            finally:
                del self.scopes[depth - 1:]
        elif line == 'RETURN':
            raise Return
        elif line == 'ENDDO':
            raise EndDo
        elif line == 'ERROR.RESet':
            self.error = False
        elif line == 'ON ERROR CONTinue':
            self.scopes[-1]['on_error'] = True
        elif word == 'OPEN':
            name = re.fullmatch(r'#1 "([^"]+)" /Create', self.expand(rest))[1]
            if name in self.files:
                raise ScriptError(f'{name} would be overwritten')
            self.open = self.files[name] = []
        elif word == 'WRITE':
            text = self.expand(rest)
            if self.open is None or not text.startswith('#1 '):
                raise ScriptError('WRITE needs the open file #1')
            self.open.append(' '.join(self.strings(text[3:])))
        elif line == 'CLOSE #1':
            self.open = None
        elif word == 'PRINT':
            self.printed.append(' '.join(self.strings(self.expand(rest).replace('%ERROR', '', 1))))
        elif word == 'Data.SAVE.Binary':
            m = re.fullmatch(r'"([^"]+)" Var\.RANGE\((\w+)\)', self.expand(rest))
            self.files[m[1]] = self.target.memory(m[2])
        else:
            raise ScriptError(f'unknown command {word}')
