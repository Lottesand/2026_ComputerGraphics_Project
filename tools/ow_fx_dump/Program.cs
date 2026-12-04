// OW 이펙트(.00D) 덤프: DataTool 2.25 의 DLL 로 CASC 를 열고 TankLib 로 청크를 읽는다.
// 사용: fxdump --types 이름...            (타입 찾기, 저장소 안 염)
//       fxdump 000000000153.00D ...       (이펙트 청크 + 재질 텍스처 목록)
//       fxdump --save <폴더> GUID...       (원본 바이트 저장, 예: 0000000012AB.004)
using System; using System.Collections; using System.Collections.Generic; using System.IO; using System.Linq; using System.Reflection;
using TankLib; using TankLib.Chunks;

class P {
    const string DIR = @"C:\Users\User\source\repos\2026_ComputerGraphics_Project\ext\overtools\";
    static readonly BindingFlags ALL = BindingFlags.Public | BindingFlags.NonPublic | BindingFlags.Static | BindingFlags.Instance;
    static Type Prog;
    static MethodInfo OpenM;
    static IDictionary Tracked;

    static string G(ulong g) => g == 0 ? "0" : $"{teResourceGUID.Index(g):X12}.{teResourceGUID.Type(g):X3}";

    static string Dump(object o, int depth = 0) {
        if (o == null) return "null";
        var t = o.GetType();
        if (o is teResourceGUID r) return G(r.GUID);
        if (o is ulong u) return (teResourceGUID.Type(u) is > 0 and < 0x200 && teResourceGUID.Index(u) != 0) ? G(u) : u.ToString("X");
        if (t.IsPrimitive || o is string || t.IsEnum) return o.ToString();
        if (depth > 3) return t.Name;
        if (o is IEnumerable e) return "[" + string.Join(", ", e.Cast<object>().Take(32).Select(x => Dump(x, depth + 1))) + "]";
        return "{" + string.Join(" ", t.GetFields(BindingFlags.Public | BindingFlags.Instance).Select(f => f.Name + "=" + Dump(f.GetValue(o), depth + 1))) + "}";
    }

    static void Types(string[] keys) {
        foreach (var n in new[] { "TankLib", "DataTool" }) {
            var asm = Assembly.LoadFrom(DIR + n + ".dll");
            Type[] ts;
            try { ts = asm.GetTypes(); } catch (ReflectionTypeLoadException e) { ts = e.Types.Where(t => t != null).ToArray(); }
            foreach (var t in ts.Where(t => keys.Any(k => t.FullName.Contains(k)) && !t.FullName.Contains("<"))) {
                Console.WriteLine(n + ": " + t.FullName);
                foreach (var f in t.GetFields(BindingFlags.Public | BindingFlags.Instance | BindingFlags.DeclaredOnly)) Console.WriteLine("  F " + f.FieldType.Name + " " + f.Name);
                foreach (var c in t.GetConstructors()) Console.WriteLine("  C " + c);
            }
        }
    }

    static void Init() {
        var dt = Assembly.LoadFrom(DIR + "DataTool.dll");
        Prog = dt.GetType("DataTool.Program");
        var flags = Activator.CreateInstance(dt.GetType("DataTool.ToolFlags"));
        flags.GetType().GetField("OverwatchDirectory").SetValue(flags, @"C:\Nexon\Overwatch");
        flags.GetType().GetField("Mode").SetValue(flags, "list-heroes");
        flags.GetType().GetField("Online").SetValue(flags, true);
        Prog.GetField("Flags", ALL).SetValue(null, flags);
        try { Prog.GetMethod("InitKeys", ALL).Invoke(null, null); } catch { }
        Prog.GetMethods(ALL).First(m => m.Name == "InitStorage").Invoke(null, new object[] { false });
        var io = dt.GetType("DataTool.Helper.IO");
        OpenM = io.GetMethods(ALL).First(m => m.Name == "OpenFile" && m.GetParameters()[0].ParameterType == typeof(ulong));
        Tracked = (IDictionary)Prog.GetField("TrackedFiles", ALL).GetValue(null);
    }

    static ulong Find(string s) {
        var parts = s.Split('.');
        var type = Convert.ToUInt16(parts[1], 16);
        var idx = Convert.ToUInt64(parts[0], 16);
        if (!Tracked.Contains(type)) return 0;
        foreach (ulong g in (IEnumerable)Tracked[type])
            if (teResourceGUID.Index(g) == (uint)idx || teResourceGUID.LongKey(g) == idx) return g;
        return 0;
    }

    static Stream Open(ulong g) => (Stream)OpenM.Invoke(null, new object[] { g });

    static void Effect(string name, ulong guid) {
        using var s = Open(guid);
        if (s == null) { Console.WriteLine("  (no stream)"); return; }
        var cd = new teChunkedData(s);
        for (int i = 0; i < cd.Chunks.Length; i++) {
            var c = cd.Chunks[i];
            var tag = cd.ChunkTags[i];
            if (c == null) { Console.WriteLine($"  [{tag}]"); continue; }
            var hdr = c.GetType().GetField("Header")?.GetValue(c);
            Console.WriteLine($"  [{tag}] {c.GetType().Name} " + (hdr != null ? Dump(hdr) : ""));
            if (c is teEffectChunkShaderSetup ss) Material(ss.Header.Material, ss.Header.MaterialData);
        }
    }

    // 재질 데이터(0B3) → 텍스처(004) 목록. TankLib.teMaterialData 가 있으면 그걸로
    static void Material(ulong mat, ulong data) {
        foreach (var g in new[] { data, mat }) {
            if (g == 0) continue;
            try {
                using var s = Open(g);
                if (s == null) { Console.WriteLine($"      {G(g)} (no stream)"); continue; }
                var type = teResourceGUID.Type(g) == 0xB3 ? typeof(teMaterialData) : typeof(teMaterial);
                var obj = Activator.CreateInstance(type, s);
                Console.WriteLine($"      {G(g)} {type.Name} " + Dump(obj));
            } catch (Exception ex) { Console.WriteLine($"      {G(g)} parse fail: {ex.InnerException?.Message ?? ex.Message}"); }
        }
    }

    static void Main(string[] a) {
        if (a.Length > 0 && a[0] == "--types") { Types(a.Skip(1).ToArray()); return; }
        Init();
        Console.WriteLine("ready");
        string saveDir = null;
        var items = a.ToList();
        if (items.Count > 1 && items[0] == "--save") { saveDir = items[1]; items = items.Skip(2).ToList(); Directory.CreateDirectory(saveDir); }
        foreach (var arg in items) {
            var guid = Find(arg);
            Console.WriteLine($"=== {arg} guid={guid:X}");
            if (guid == 0) continue;
            if (saveDir != null) {
                using var s = Open(guid);
                if (s == null) { Console.WriteLine("  (no stream)"); continue; }
                using var f = File.Create(Path.Combine(saveDir, arg));
                s.CopyTo(f);
                Console.WriteLine($"  saved {f.Length} bytes");
                continue;
            }
            if (teResourceGUID.Type(guid) == 0x0D) Effect(arg, guid);
            else if (teResourceGUID.Type(guid) is 0x08 or 0xB3) Material(teResourceGUID.Type(guid) == 0x08 ? guid : 0, teResourceGUID.Type(guid) == 0xB3 ? guid : 0);
        }
    }
}
