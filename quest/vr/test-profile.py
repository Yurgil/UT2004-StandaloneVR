"""No headset or game files needed. Run with python3 -B quest/vr/test-profile.py."""
import math
from profile_arenas import samples, report, runtime_records, runtime_summary


def interval(arena="DM-Rankin", eyes=2, count=360, ready=360, alive=360, p99=15, slowest=71):
    return (f"UTStereo: Perf eyes={eyes} n=360 fps=72.00 avg=13.89 p95=14.5 p99={p99} "
            f"worst=18 low1=58 slow=2 slowest60={slowest}\n"
            f"UTStereo: Match arena={arena} ready={ready} bots=5 alive={alive} n={count}\n")


log = (interval("DM-Antalus") + interval(eyes=1) + interval(eyes=0) + interval(count=359) +
       interval(ready=359) + interval(alive=0) + interval() + interval(alive=320))
rows = list(samples(log, "DM-Rankin"))
assert len(rows) == 2
assert len(list(samples(interval("DOM-Outrigger"), "DOM-OutRigger"))) == 1
summary = report(rows)
assert summary["frames"] == 720 and summary["missed"] == 4 and summary["alive"] == 680
assert summary["fps"] == 72 and summary["meets60"]
assert not report(list(samples(interval(p99=16.67), "DM-Rankin")))["meets60"]
assert not report(list(samples(interval(slowest=59), "DM-Rankin")))["meets60"]
legacy = report(list(samples(interval().replace(" slowest60=71", ""), "DM-Rankin")))
assert math.isnan(legacy["slowest60"]) and not legacy["meets60"]
timed=interval().replace("UTStereo:", "12-28 23:59:59.330 123 456 I UTStereo:")
records=list(runtime_records("\n".join(
    f"12-28 23:59:{second}.000 {pid} 567 I VrApi  : FPS={fps}/72,Prd=27ms,Stale={72-fps},"
    for second,pid,fps in [(56,123,10),(57,123,71),(58,123,55),(58,111,66),(59,123,72)])))
runtime=runtime_summary(list(samples(timed, "DM-Rankin")),records)
assert runtime=={"runtime_count":3, "runtime_min":55, "runtime_mean":66,
                 "runtime_below60":1, "runtime_stale":18}
assert runtime_summary([],records)["runtime_stale"]==""
assert runtime_summary(list(samples(timed,"DM-Rankin")),[])["runtime_below60"]==""
combat=interval().replace("alive=360 n=360","alive=360 n=360 primary=8 alternate=7 hpMin=27 kills=3 deaths=1 "
                          "work95=9.62 work99=12.11 overBudget=2 shaderStalls=1 shaderMs=5.21 textureMs=0.40 "
                          "passes=20.0 maxPasses=24 primitives=536.7 indexHits=40 indexAttempts=65")
actual=report(list(samples(combat*2,"DM-Rankin")))
assert actual["primary_frames"]==16 and actual["alternate_frames"]==14
assert actual["hp_min"]==27 and actual["deaths_end"]==1 and actual["kills_end"]==3
assert actual["work_over_16ms67"]==4 and actual["shader_stalls"]==2 and actual["shader_ms"]==10.42
assert actual["passes"]==20 and actual["max_passes"]==24 and actual["primitives"]==536.7
assert actual["index_hits"]==80 and actual["index_attempts"]==130
with_timings=combat.replace("work95=", "longWait=2 workMax=21.4321 work95=")
peaks=report(list(samples(with_timings*2,"DM-Rankin")))
assert peaks["work_worst_ms"]==21.4321 and peaks["waits_over_16ms67"]==4
assert "work_worst_ms" not in actual
assert not report(list(samples(interval(slowest=59.9999),"DM-Rankin")))["meets60"]
assert report(list(samples(interval(p99=16.6666),"DM-Rankin")))["meets60"]
def crossing(value):
    return interval().replace("alive=360",f"alive=360 joined60={value} binaries=2 saved=1")
contiguous=report(list(samples(crossing(12)+crossing(55)+crossing(0), "DM-Rankin")))
assert contiguous["within_window_60"]==71 and contiguous["slowest60"]==55 and not contiguous["meets60"]
assert contiguous["continuous_boundaries"]==1 and contiguous["cache_loads"]==6 and contiguous["cache_writes"]==3
print("Stereo samples, map identity, match readiness, deaths and frame budgets passed")
