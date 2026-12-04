// 개발용: 라이브러리 형 멤버 보기 (dotnet run -- api 형이름글자)
static class Api {
    public static void Dump(string pat) {
        foreach (var asm in AppDomain.CurrentDomain.GetAssemblies().Where(a => a.GetName().Name.StartsWith("CUE4Parse")))
        foreach (var t in asm.GetTypes().Where(t => t.IsPublic && t.Name.Contains(pat))) {
            Console.WriteLine($"== {t.FullName} : {t.BaseType?.Name}");
            foreach (var m in t.GetMembers(System.Reflection.BindingFlags.Public | System.Reflection.BindingFlags.Instance | System.Reflection.BindingFlags.Static | System.Reflection.BindingFlags.DeclaredOnly)) Console.WriteLine("   " + m);
        }
    }
}
