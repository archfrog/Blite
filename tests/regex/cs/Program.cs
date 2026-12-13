using System; using System.IO; using System.Text; using System.Text.RegularExpressions; using BriefLite.Highlighting; using BriefLite.Characters;
class P { static void Main(string[] a) {
  var pats = File.ReadAllLines(a[0]); var lines = File.ReadAllLines(a[1]);
  var o = new StringBuilder();
  for (int p=0;p<pats.Length;p++) {
    var re = PosixRegex.Compile(pats[p].Substring(1), pats[p][0]=='1');
    if (re==null) { o.Append("p"+p+" FAIL\n"); continue; }
    int paint = re.GroupNumberFromName("paint");
    for (int l=0;l<lines.Length;l++) {
      string t=lines[l]; int[] map=CodePoints.Utf16IndexMap(t); var sb=new StringBuilder(); int pos=0;
      try {
      while (pos<=t.Length) { var m=re.Match(t,pos); if(!m.Success) break;
        sb.Append(" "+map[m.Index]+":"+(map[m.Index+m.Length]-map[m.Index]));
        if (paint>=0 && m.Groups[paint].Success) sb.Append("/"+map[m.Groups[paint].Index]+":"+(map[m.Groups[paint].Index+m.Groups[paint].Length]-map[m.Groups[paint].Index]));
        pos = m.Length>0 ? m.Index+m.Length : m.Index+1; }
      } catch (RegexMatchTimeoutException) { sb.Append(" TIMEOUT"); }
      if (sb.Length>0) o.Append("p"+p+" l"+l+":"+sb+"\n");
    }
  }
  File.WriteAllText(a[2], o.ToString());
}}
