"""Comparison snapshots must survive a join of different CMP operands."""
from tools.recomp import config
from tools.recomp.translator import FunctionTranslator, _merge_flag_states
from tools.recomp.disasm import Operand

BASE = 0x10000

def translate_join(consumer=bytes.fromhex('0f95c0c3')):
    # test ecx,ecx; jz alternate; cmp eax,edx; jmp join; nop;
    # alternate: cmp ebx,esi; join: consumer.
    image = bytes.fromhex('85c9740539d0eb039039f3') + consumer
    config._install([config.Section('.text', BASE, len(image), 0, len(image), True)],
                              entry_point=BASE, kernel_thunk_addr=BASE,
                              origin='flag-join-test')
    db = {BASE: {'start': hex(BASE), 'end': BASE + len(image),
                 '_addr': BASE, 'size': len(image)}}
    return FunctionTranslator(image, db).translate_function(BASE, db[BASE])

def test_different_cmp_operands_join_for_setne():
    code = translate_join()
    assert 'CMP_NE(_fa, _fb)' in code, code
    assert '_flags /* setne */' not in code

def test_different_cmp_operands_join_for_cmovne():
    code = translate_join(bytes.fromhex('0f45c7c3'))
    assert 'if (CMP_NE(_fa, _fb)) eax = edi;' in code, code

def test_unknown_path_is_not_guessed():
    assert _merge_flag_states([None, ('cmp', [])]) is None

def test_mixed_operations_are_not_guessed():
    a = Operand(type='reg', reg='eax')
    b = Operand(type='reg', reg='edx')
    assert _merge_flag_states([('cmp', [a, b]), ('test', [a, b])]) is None

def test_mixed_widths_merge_to_the_width_free_marker():
    wide = [Operand(type='reg', reg='eax'), Operand(type='reg', reg='edx')]
    narrow = [Operand(type='reg', reg='al'), Operand(type='reg', reg='dl')]
    kind, _ = _merge_flag_states([('cmp', wide), ('cmp', narrow)])
    assert kind == '__cmp_any_width'
    kind, _ = _merge_flag_states([('test', narrow), ('test', wide)])
    assert kind == '__test_any_width'
    # The marker merges again with either width at a later join.
    kind, _ = _merge_flag_states([('__cmp_any_width', wide), ('cmp', wide)])
    assert kind == '__cmp_any_width'

def test_same_width_merge_is_unchanged():
    a = [Operand(type='reg', reg='eax'), Operand(type='reg', reg='edx')]
    b = [Operand(type='reg', reg='ebx'), Operand(type='reg', reg='esi')]
    assert _merge_flag_states([('cmp', a), ('cmp', b)]) == ('cmp', a)

def translate_mixed_width_join(consumer):
    # Same shape as translate_join, but the alternate edge is `cmp al, 5`
    # (8-bit) and the other `cmp eax, edx` (32-bit): sub_00146150 in NFSU2,
    # where a slot-9 byte test and a slot-0x1D dword compare share one jne.
    image = bytes.fromhex('85c9740539d0eb03903c05') + consumer
    config._install([config.Section('.text', BASE, len(image), 0, len(image), True)],
                              entry_point=BASE, kernel_thunk_addr=BASE,
                              origin='flag-join-width-test')
    db = {BASE: {'start': hex(BASE), 'end': BASE + len(image),
                 '_addr': BASE, 'size': len(image)}}
    return FunctionTranslator(image, db).translate_function(BASE, db[BASE])

def test_mixed_width_join_answers_jne_from_the_snapshot():
    code = translate_mixed_width_join(bytes.fromhex('0f95c0c3'))   # setne al; ret
    assert 'CMP_NE(_fa, _fb)' in code, code
    assert '_flags /* setne */' not in code

def test_mixed_width_join_answers_signed_and_unsigned_compares():
    assert 'CMP_L(_fas, _fbs)' in translate_mixed_width_join(bytes.fromhex('0f9cc0c3'))   # setl al
    assert 'CMP_B(_fa, _fb)' in translate_mixed_width_join(bytes.fromhex('0f92c0c3'))     # setb al

def test_mixed_width_join_does_not_guess_the_sign_flag():
    # SF is the top bit of the difference at the compare's own width, which
    # differs between the edges: js stays on the fallback.
    code = translate_mixed_width_join(bytes.fromhex('0f98c0c3'))       # sets al
    assert '_flags /* sets */' in code, code
