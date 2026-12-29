import sys; from drive import *
c = {"arabic": "en" not in sys.argv, "dark": "light" not in sys.argv, "turn": 0}; u = Ui(c, name="tour")
N = [238, 170, 102, 34] if c["arabic"] else [34, 102, 170, 238]; L = (lambda x: 272 - x) if c["arabic"] else (lambda x: x)
u.wait(900).shot("t1").tap(N[1], 450).wait(700).shot("t2").tap(136, 80).wait(900).shot("t3").tap(N[2], 450).shot("t4").tap(L(70), 95).shot("t5")
u.tap(N[2], 450).tap(L(200), 95).shot("t6").tap(N[2], 450).tap(L(70), 200).shot("t7").tap(N[2], 450).tap(L(200), 200).shot("t8").tap(N[3], 450).shot("t9").tap(L(238), 22).shot("t10").end(); sheet(u.n)
