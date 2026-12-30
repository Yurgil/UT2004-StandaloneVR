"""Measure real stereo submissions on the connected Quest, or print an offline plan."""
import argparse
from collections import defaultdict
import csv
import datetime
import json
import os
from pathlib import Path
import re
import subprocess
import time

PACKAGE = "org.recompvr.ut2004"
ACTIVITY = PACKAGE + "/com.ut2004.android.GameActivity"
ARENA = re.compile(r"(?:DM|AS|ONS|CTF|DOM|BR)-[A-Za-z0-9_-]+")
SAMPLE = "DM-Rankin DM-Antalus CTF-FaceClassic BR-Anubis DOM-Suntemple AS-MotherShip ONS-Torlan ONS-Dria".split()
LOG_TIME = re.compile(r"^(\d\d-\d\d \d\d:\d\d:\d\d[.]\d+)\s+(\d+)\s")
VR_FPS = re.compile(r"\bVrApi\s*: FPS=(\d+)/(\d+),.*?\bStale=(\d+),")


def arenas(root, selected, full):
    stock = sorted(p.stem for p in (root / "Maps").glob("*.ut2") if ARENA.fullmatch(p.stem))
    if not stock:
        raise ValueError("No arenas in the single game installation")
    if full:
        if selected:
            raise ValueError("Choose either --all or named maps")
        return stock
    # UT reports DOM-Outrigger for the stock file DOM-OutRigger.ut2.
    # Resolve pasted names against our allow-list before building any intent.
    lookup = {name.casefold(): name for name in stock}
    targets = []
    for name in selected or SAMPLE:
        if name.casefold() not in lookup:
            raise ValueError("Unknown map in this installation: " + name)
        targets.append(lookup[name.casefold()])
    return targets


def samples(log, arena):
    """Pair telemetry with actual loaded maps. Never include a menu or an empty lobby."""
    pending = None
    for line in log.splitlines():
        fields = dict(re.findall(r"(\w+)=([^\s]+)", line))
        if "Perf eyes=" in line:
            pending = fields if fields.get("eyes") == "2" else None
            stamp=LOG_TIME.match(line)
            if pending and stamp:
                pending.update(stamp=stamp[1],pid=stamp[2])
        elif "Match arena=" in line and pending:
            if (fields.get("arena", "").casefold() == arena.casefold()
                    and pending["n"] == fields.get("n")
                    and fields.get("ready") == pending["n"]
                    and int(fields["alive"]) > 0):
                yield dict(pending, **fields)
            pending = None


def runtime_records(log):
    for line in log.splitlines():
        match=VR_FPS.search(line)
        stamp=LOG_TIME.match(line)
        if match and stamp:
            yield stamp[1],stamp[2],int(match[1]),int(match[2]),int(match[3])


def runtime_summary(rows, records):
    """VrApi logs a second late on this headset. Keep two seconds clear of focus boundaries."""
    selected=[]
    for row in rows:
        if "stamp" not in row:
            continue
        t=datetime.datetime.strptime("2000-"+row["stamp"],"%Y-%m-%d %H:%M:%S.%f")
        window=int(row["n"])/float(row["fps"])
        start=(t-datetime.timedelta(seconds=window-2)).strftime("%m-%d %H:%M:%S.%f")[:18]
        selected.extend((fps,stale) for stamp,pid,fps,_,stale in records
                        if row["pid"]==pid and start<=stamp<=row["stamp"])
    rates=[fps for fps,_ in selected]
    return dict(runtime_count=len(selected),
                runtime_mean=round(sum(rates)/len(rates),2) if rates else "",
                runtime_min=min(rates) if rates else "",
                runtime_below60=sum(fps<60 for fps in rates) if rates else "",
                runtime_stale=sum(stale for _,stale in selected) if selected else "")


def report(rows):
    frames = sum(int(row["n"]) for row in rows)
    duration_ms = sum(int(row["n"]) * 1000 / float(row["fps"]) for row in rows)
    within = min(float(row.get("slowest60", "nan")) for row in rows)
    # The first row may immediately follow discarded warmup. A zero sentinel
    # denotes a break in the focused sequence (or legacy telemetry).
    joined = [float(row.get("joined60", 0)) for row in rows[1:] if float(row.get("joined60", 0)) > 0]
    slowest = min([within, *joined])
    result=dict(fps=round(frames * 1000 / duration_ms, 2),
                min_fps=min(float(row["fps"]) for row in rows),
                worst_p95=max(float(row["p95"]) for row in rows),
                worst_p99=max(float(row["p99"]) for row in rows),
                worst_ms=max(float(row["worst"]) for row in rows),
                min_low1=min(float(row["low1"]) for row in rows),
                slowest60=slowest,
                missed=sum(int(row["slow"]) for row in rows),
                frames=frames,
                alive=sum(int(row["alive"]) for row in rows),
                meets60=slowest >= 60 and all(float(row["fps"]) >= 60 and float(row["p99"]) <= 1000/60 for row in rows))
    if "primary" in rows[0]:
        result.update(primary_frames=sum(int(r["primary"]) for r in rows),
                      alternate_frames=sum(int(r["alternate"]) for r in rows),
                      hp_min=min(int(r["hpMin"]) for r in rows),
                      kills_end=int(rows[-1]["kills"]), deaths_end=int(rows[-1]["deaths"]),
                      work_p95=max(float(r["work95"]) for r in rows),
                      work_p99=max(float(r["work99"]) for r in rows),
                      work_over_16ms67=sum(int(r["overBudget"]) for r in rows),
                      shader_stalls=sum(int(r["shaderStalls"]) for r in rows),
                      shader_ms=round(sum(float(r["shaderMs"]) for r in rows),2),
                      texture_ms=round(sum(float(r["textureMs"]) for r in rows),2))
    if "workMax" in rows[0]:
        result.update(work_worst_ms=max(float(r["workMax"]) for r in rows),
                      waits_over_16ms67=sum(int(r["longWait"]) for r in rows))
    if "passes" in rows[0]:
        def weighted(key):
            return round(sum(int(r["n"])*float(r[key]) for r in rows)/frames,1)
        result.update(passes=weighted("passes"),max_passes=max(int(r["maxPasses"]) for r in rows),
                      primitives=weighted("primitives"))
    if "indexHits" in rows[0]:
        result.update(index_hits=sum(int(r["indexHits"]) for r in rows),
                      index_attempts=sum(int(r["indexAttempts"]) for r in rows))
    if "joined60" in rows[0]:
        result.update(within_window_60=within,continuous_boundaries=len(joined),
                      cache_loads=sum(int(r["binaries"]) for r in rows),
                      cache_writes=sum(int(r["saved"]) for r in rows))
    return result


def summarize(dest):
    groups=defaultdict(list)
    with (dest/"windows.csv").open(newline="") as f:
        for row in csv.DictReader(f):
            if row["eyes"]!="2" or row["ready"]!=row["n"] or int(row["alive"])<=0:
                raise ValueError("Unexpected lobby, menu or inactive sample")
            groups[row["arena"]].append(row)
    results=[]
    # Read each multi-arena log once. Older captures can supply runtime.log separately.
    extra=dest/"runtime.log"
    extra_records=set(runtime_records(extra.read_text())) if extra.exists() else set()
    log_cache={}
    for name,rows in groups.items():
        source=dest/Path(rows[0].get("source",name+".log")).name
        if source not in log_cache:
            log=source.read_text() if source.exists() else ""
            log_cache[source]=(log,set(runtime_records(log)) | extra_records)
        log,records=log_cache[source]
        if "stamp" not in rows[0] and records:
            # Match raw measurements to older CSV rows without timestamps.
            candidates=iter(samples(log,name))
            for row in rows:
                match=next((s for s in candidates
                            if all(s.get(k)==row[k] for k in ("n","fps","p99","worst","alive"))),None)
                if match and "stamp" in match:
                    row.update(stamp=match["stamp"],pid=match["pid"])
        result=report(rows)
        result.update(runtime_summary(rows,records))
        result.update(arena=name,windows=len(rows),bots=min(int(r["bots"]) for r in rows))
        results.append(result)
    if results:
        with (dest/"arenas.csv").open("w",newline="") as f:
            columns=["arena","windows","bots"]+[k for k in results[0] if k not in ("arena","windows","bots")]
            writer=csv.DictWriter(f,columns)
            writer.writeheader()
            writer.writerows(results)
        n=len(results)
        print("Measured",n,"arenas.",sum(r["min_fps"]>=60 for r in results),
              "averaged >=60 in every sample,",sum(r["slowest60"]>=60 for r in results),
              "also held >=60 over consecutive frames,",sum(r["meets60"] for r in results),
              "met all thresholds.",flush=True)
    return results


def adb(*args):
    return subprocess.check_output([os.environ["ADB"], "-d", *args],
                                   text=True, timeout=25, errors="replace").strip()


def save_settings(dest, args, targets):
    # Several renderer revisions may use the same diagnostic version name.
    # Identify the APK on the headset even if the host has already rebuilt it.
    paths=adb("shell","pm","path",PACKAGE).splitlines()
    apk=next((p[8:] for p in paths if p.startswith("package:") and p.endswith("/base.apk")),None)
    digest=adb("shell","sha256sum",apk).split()[0] if apk else None
    settings=dict(started=datetime.datetime.now().astimezone().isoformat(timespec="seconds"),
                  device=adb("shell","getprop","ro.product.model"),
                  firmware=adb("shell","getprop","ro.build.version.incremental"),
                  android=adb("shell","getprop","ro.build.version.release"),
                  package=PACKAGE,apk_sha256=digest,
                  arguments=vars(args),arenas=targets)
    (dest/"run.json").write_text(json.dumps(settings,indent=2)+"\n")


def device_status(dest, arena):
    state = adb("shell", "dumpsys thermalservice | grep 'Thermal Status:'; dumpsys battery")
    def value(key):
        hit = re.search(r"^\s*" + key + r":\s*(-?\d+)", state, re.M)
        return int(hit.group(1)) if hit else -1
    thermal, level, temperature = (value(k) for k in ("Thermal Status", "level", "temperature"))
    with (dest / "device.log").open("a") as out:
        print(datetime.datetime.now().isoformat(timespec="seconds"), arena, "thermal", thermal,
              "battery", level, "battery_c", temperature / 10, file=out)
    if thermal >= 3 or 0 <= level < 10:
        raise SystemExit("Stopped for headset thermal status or battery. See " + str(dest / "device.log"))


def measure(route, args, log_path):
    # Only called after the APK identity and map allow-list checks.
    length=args.windows+args.warmup
    base = ["am", "start", "-W", "-n", ACTIVITY, "--es", "arena", ",".join(route),
            "--ei", "bots", str(args.bots), "--ei", "options", str(args.options),
            "--ei", "windows", str(length), "--ei", "seed", str(args.seed),
            "--ez", "move", str(args.move).lower()]
    if args.combat:
        base.extend(["--ez","combat","true"])
    if args.wake:
        adb("shell", "input", "keyevent", "KEYCODE_WAKEUP")
        time.sleep(0.8)  # allow Android to provide the SDL window after standby
    status=adb("shell", *base)
    if "Status: ok" not in status:
        raise RuntimeError(status)
    pid=adb("shell", "pidof " + PACKAGE + " || true")
    if not pid.isdecimal():
        raise RuntimeError("Missing game process")
    start=time.monotonic()
    # A headset on a stand can lose focus partway through a window. Allow
    # time to reacquire focus without counting the interrupted samples.
    end=start + 65 + 14*length
    index=0
    arena=route[0]
    # The system log is a short ring buffer, often shorter than a full run.
    history={}
    while time.monotonic() < end:
        time.sleep(3)
        if args.wake:
            adb("shell", "input", "keyevent", "KEYCODE_WAKEUP", "KEYCODE_UNKNOWN")
        out=adb("logcat", "--pid="+pid, "-d", "-v", "threadtime", "UTStereo:I", "UTGameVR:I", "VrApi:I", "*:E")
        history.update(dict.fromkeys(s for s in out.splitlines() if " VrApi " not in s or "FPS=" in s))
        text="\n".join(history)
        log_path.write_text(text+"\n")
        current=list(samples(text,arena))
        if len(current) >= length:
            yield arena,current[args.warmup:length]
            index+=1
            if index==len(route):
                return
            arena=route[index]
            device_status(log_path.parent,arena)
            end=time.monotonic() + 40 + 14*length
        if adb("shell", "pidof " + PACKAGE + " || true") != pid:
            break
        if time.monotonic()-start>20 and "Current EGL" not in text:
            raise RuntimeError("No XR graphics context for " + arena)
    raise RuntimeError("No complete in-match sample for "+arena+". See "+str(log_path))


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("maps",nargs="*")
    parser.add_argument("--all",action="store_true")
    parser.add_argument("--report",type=Path,help="Rebuild a local test summary without connecting to a headset")
    parser.add_argument("--run",action="store_true",help="Start offline tests. The default only lists maps.")
    parser.add_argument("--wake",action="store_true",help="Send a wake key during the explicit test, without changing headset settings")
    parser.add_argument("--bots",type=int,default=5,choices=range(16))
    parser.add_argument("--seed",type=int,default=2004)
    parser.add_argument("--move",action="store_true",help="Move and turn in the offline test when Touch tracking is absent")
    parser.add_argument("--combat",action="store_true",help="Sweep the hand, fire bursts, jump and cycle weapons without a tracked Touch")
    parser.add_argument("--options",type=int,default=51191)
    parser.add_argument("--warmup",type=int,default=2,help="Number of five-second windows to discard per arena")
    parser.add_argument("--windows",type=int,default=6)
    parser.add_argument("--batch",type=int,choices=range(1,17),default=1,
                        help="Consecutive offline maps per application launch")
    args=parser.parse_args()
    if args.report:
        if args.run or args.maps or args.all or args.report.resolve().parent!=Path(".local/tests/quest").resolve():
            parser.error("Pass only a local test run directory to --report")
        summarize(args.report)
        return
    if args.windows<1 or args.warmup<0 or not 0<=args.options<=65535 or not 0<=args.seed<2**31:
        parser.error("Invalid options, warmup or window count")
    try:
        targets=arenas(Path(os.environ["UT2004_DATA_ROOT"]),args.maps,args.all)
    except ValueError as error:
        parser.error(str(error))
    if len(targets)!=len(set(targets)):
        parser.error("Use distinct map names, or a separate run for repeats")
    print(len(targets),"arenas, options",args.options,"bots",args.bots,flush=True)
    if not args.run:
        print(*targets,sep="\n")
        return
    if adb("shell","getprop","ro.product.model")!="Quest 3":
        parser.error("Expected one Quest 3 on USB")
    if "versionName=55.10 VR benchmark" not in adb("shell","dumpsys","package",PACKAGE):
        parser.error("Install the separate benchmark APK first")
    if adb("shell","pidof "+PACKAGE+" || true"):
        parser.error("Close the benchmark before starting a new run")
    dest=Path(".local/tests/quest") / datetime.datetime.now().strftime("%Y%m%d-%H%M%S")
    dest.mkdir(parents=True)
    print("Results",dest,flush=True)
    save_settings(dest,args,targets)
    failed=[]
    with (dest/"windows.csv").open("x",newline="") as f:
        writer=None
        next_map=attempt=0
        while next_map<len(targets):
            route=targets[next_map:next_map+(1 if attempt else args.batch)]
            device_status(dest,route[0])
            path=dest / (route[0]+(f".retry{attempt}" if attempt else "")+".log")
            try:
                for name,rows in measure(route,args,path):
                    for row in rows:
                        row.update(options=args.options,requested_bots=args.bots,seed=args.seed,
                                   move=int(args.move),combat=int(args.combat),source=path.name)
                        if not writer:
                            writer=csv.DictWriter(f,list(row))
                            writer.writeheader()
                        writer.writerow(row)
                    f.flush()
                    print(name,report(rows),flush=True)
                    next_map+=1
                    attempt=0
            except (RuntimeError,subprocess.TimeoutExpired) as problem:
                attempt+=1
                print(targets[next_map],"attempt",attempt,problem,flush=True)
                if attempt>=3:
                    failed.append(targets[next_map])
                    next_map+=1
                    attempt=0
            finally:
                adb("shell","am","force-stop",PACKAGE)
    device_status(dest,"end")
    summarize(dest)
    if failed:
        raise SystemExit("No sample for: "+" ".join(failed))


if __name__=="__main__":
    main()
