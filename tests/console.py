"""Run only in a disposable copy. Drive the actual Windows console, never the user's window."""
import ctypes as C
from ctypes import wintypes as W
from pathlib import Path
import subprocess as sp
import sys
import time

def run(exe):
    api = C.WinDLL("kernel32", use_last_error=True)
    api.CreateFileW.restype = W.HANDLE
    api.CreateFileW.argtypes = [W.LPCWSTR,W.DWORD,W.DWORD,W.LPVOID,W.DWORD,W.DWORD,W.HANDLE]
    def device(name):
        return W.HANDLE(api.CreateFileW(name, 0xc0000000, 3, None, 3, 0, None))
    class Coord(C.Structure):
        _fields_ = [('x',C.c_short),('y',C.c_short)]
    class Info(C.Structure):
        _fields_ = [('size',Coord),('cursor',Coord),('attr',W.WORD),
                    ('window',W.SMALL_RECT),('maximum',Coord)]
    class Record(C.Structure):
        _fields_ = [('type',W.WORD),('down',W.BOOL),('repeat',W.WORD),
                    ('vk',W.WORD),('scan',W.WORD),('char',W.WCHAR),('ctrl',W.DWORD)]
    ci = device('CONIN$')
    def send(keys):
        for ch in keys:
            vk = {'↑':38,'↓':40,'←':37,'→':39}.get(ch,ord(ch.upper()))
            arrow = ch in '↑↓←→'
            event = Record(1,1,1,vk,C.windll.user32.MapVirtualKeyW(vk,0),
                           '\0' if arrow else ch,256 if arrow else 0)
            for pressed in (1,0):
                event.down = pressed
                count = W.DWORD()
                assert api.WriteConsoleInputW(ci,C.byref(event),1,C.byref(count)) and count.value == 1
            time.sleep(.045)
    def screen():
        out = device('CONOUT$')
        info = Info()
        assert api.GetConsoleScreenBufferInfo(out,C.byref(info)), C.get_last_error()
        w = info.size.x
        buf = C.create_unicode_buffer(w*23+1)
        n = W.DWORD()
        lines = []
        for i in range(23):
            assert api.ReadConsoleOutputCharacterW(out,buf,w,Coord(0,info.window.Top+i),C.byref(n))
            lines.append(buf[:n.value].rstrip())
        api.CloseHandle(out)
        return '\n'.join(lines)
    def expect(token, delay=5, dump=False):
        end = time.monotonic() + delay
        while True:
            time.sleep(.04)
            frame = screen()
            if token in frame:
                print('PASS',token,flush=True)
                if dump: print(frame,flush=True)
                break
            if game.poll() is not None or time.monotonic() > end:
                error = game.stderr.read().decode('utf8', errors='replace') if game.poll() is not None else ''
                raise AssertionError((token,game.poll(),error,frame))
    game = sp.Popen([str(exe)],stdin=None,stdout=None,stderr=sp.PIPE,close_fds=True)
    try:
        expect('Q / BOX',dump=True)
        assert '课堂演示' not in screen()
        # Let all ten batches render, including the last one. F bypasses late frames.
        send('4s t')
        expect('第 4500 / 5000 回合', 12)
        expect('第 5000 / 5000 回合', dump=True)
        assert screen().count('%') == 10
        expect('策略未通关，步数截断')
        send('vh')
        expect('分批统计')
        expect('步数截断')
        send('  p')
        expect('0 / 120')
        send('n')
        expect('1 / 120')
        send('qqq')
        expect('解题实验室')
        send('6')
        expect('HOW TO PLAY')
        send('q5 ')
        expect('输入新数值')
        send('5000 j')
        expect('势能开    训练奖励', dump=True)
        send('jq3')
        expect('SELECT')
        send(' d')
        expect('步数 1',dump=True)
        expect('下次 势能关')
        send('z')
        expect('步数 0')
        send('dd')
        expect('通关！')
        send('rb ')
        expect('已暂停')
        send('n+')
        expect('1 / 2')
        send(' ')
        expect('最短路通关')
        time.sleep(.55)
        send('t')
        expect('TRAIN')
        send(' ')
        expect('已暂停')
        expect('塑形项   0.00')
        expect('势能     未参与计算')
        assert '第 500 /' in screen()
        send('n')
        expect('第 1000 /')
        time.sleep(.6)
        assert '第 1000 /' in screen()
        send('n' * 8)
        expect('第 5000 / 5000 回合')
        expect('已暂停')
        send('n')
        expect('Q-LEARNING   /   REPLAY',dump=True)
        assert '900 ms' in screen() and '0 / 2' in screen()
        start = time.monotonic()
        expect('1 / 2')
        interval = time.monotonic() - start
        print('first step seconds', interval, flush=True)
        assert .70 < interval < 1.3
        expect('回放结束')
        send('qp')
        expect('已暂停')
        expect('0 / 2')
        expect('塑形 0.00  奖励 -1.00')
        send('→')
        expect('1 / 2')
        send('←-')
        expect('0 / 2')
        expect('1400 ms')
        send('nn')
        expect('回放结束')
        time.sleep(1.55)
        assert '2 / 2' in screen()
        send('←')
        expect('1 / 2')
        send('qvh')
        expect('分批统计')
        send('←')
        expect('第 10 批   势能关')
        send('→')
        expect('第 1 批   势能关')
        send('  k')
        expect('已更新')
        send('o')
        expect('REPLAY')
        send('qv')
        expect('SCORE',dump=True)
        send(' t')
        expect('TRAIN')
        send('q')
        expect('已取消训练')
        send('j')
        expect('下次 势能开',dump=True)
        expect('策略 势能关')
        send('t ')
        expect('已暂停',dump=True)
        expect('第 1 批   势能开')
        expect('塑形项 = gamma x 后势能 - 前势能')
        expect('Q(开) - Q(关) = -14.240')
        expect('Q  0.000 -> -14.640')
        send('f')
        expect('势能 -4 -> -2',dump=True)
        expect('塑形 +2.02  奖励 1.02')
        send('n')
        expect('势能 -2 -> 0')
        expect('基础 99  塑形 +2.00  奖励 101.00')
        send('←')
        expect('势能 -4 -> -2')
        send('qj')
        expect('下次 势能关')
        expect('策略 势能开')
        send('vh')
        expect('第 1 批   势能开')
        send('→')
        expect('第 2 批   势能开',dump=True)
        send('  ko')
        expect('冻结不更新 Q')
        expect('塑形 +2.02  奖励 1.02')
        send('q')
        send('dx')
        expect('EXPERIMENT')
        for k, token in zip('1234', ['剪枝开','SARSA','塑形开','死格开']):
            send(k)
            expect(token, dump=k=='2')
            expect('超限表示' if k=='1' else '冻结评估关闭探索')
        send('q')
        expect('步数 1')
        send('p')
        expect('已暂停')
        send('qqq2 ')
        expect('VERSUS')
        send('→')
        expect('步数 1',dump=True)
        send('z')
        expect('步数 0')
        send('nnnn')
        expect('双人 5')
        send('qq4 b')
        expect('确定无解')
        send('uww jqtf')
        expect('初始即死锁')
        send('vh')
        expect('本批没有合法动作更新')
        send('  urqqq1 g')
        expect('x 表示')
        send('l')
        expect('REPLAY')
        send('qqq')
        expect('解题实验室')
        send('1sss x3')
        expect('冻结评估关闭探索', 12, True)
        rows = screen().splitlines()
        assert '势能关 / 开' in rows[8]
        assert '塑形关' in rows[12] and '步数截断' in rows[12]
        assert '塑形开' in rows[14] and '40 步' in rows[14]
        assert '首胜 无' in rows[13] and '首胜 第 692 回合' in rows[15]
        assert '末批' in rows[13] and '末批' in rows[15]
        send('qqq3 us 1 qb')
        expect('REPLAY')
        send('qt')
        expect('TRAIN')
        send('f')
        expect('策略未通关')
        send('v')
        expect('步数上限低于最短路')
        send(' qqq')
        assert game.wait(5) == 0
    finally:
        if game.poll() is None: game.kill()
        api.CloseHandle(ci)

if __name__=='__main__':
    if len(sys.argv) == 2:
        import tempfile, shutil
        exe=Path(sys.argv[1]).resolve(strict=True)
        with tempfile.TemporaryDirectory(dir=exe.parent) as d:
            shutil.copy2(exe,d)
            shutil.copytree(exe.parent/'policies',Path(d)/'policies')
            si=sp.STARTUPINFO()
            si.dwFlags |= sp.STARTF_USESHOWWINDOW
            si.wShowWindow=0
            log=Path(d)/'screen.log'
            proc=sp.run([sys.executable,__file__,str(Path(d)/exe.name),str(log)],
                        startupinfo=si,creationflags=sp.CREATE_NEW_CONSOLE,timeout=90)
            print(log.read_text(encoding='utf8'))
            sys.exit(proc.returncode)
    else:
        import traceback
        with open(sys.argv[2],'w',encoding='utf8') as log:
            sys.stdout = log
            try: run(Path(sys.argv[1]))
            except Exception:
                traceback.print_exc(file=log)
                sys.exit(1)
