using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Text;

namespace WorkIssues.Setup
{
    // Same UTF-8 and key rules as the mod. Unknown keys removed by a new
    // version remain in the complete snapshot and are commented out here.
    internal sealed class Preferences
    {
        // The defaults show these as commented examples. An explicit line
        // in a user file still overrides the common fee for that one venue.
        private static readonly HashSet<string> ClubFees = new HashSet<string>(StringComparer.Ordinal) {
            "PrivateFeeHearts","ExtraFeeHearts","PrivateFeeNine","ExtraFeeNine",
            "PrivateFeeDelights","ExtraFeeDelights"
        };
        private readonly Dictionary<string,string> values = new Dictionary<string,string>(StringComparer.Ordinal);
        private readonly List<string> order = new List<string>();
        private readonly List<string> lines = new List<string>();
        private readonly Dictionary<string,int> rows = new Dictionary<string,int>();
        private readonly string eol;
        private readonly bool bom;
        private readonly string label;

        private Preferences(byte[] data, int index)
        {
            label = Layout.Archived[index];
            if (data == null || data.Length > 1024 * 1024) throw Invalid("tamanho inesperado");
            string body;
            try { body = Codec.Utf8.GetString(data); }
            catch (DecoderFallbackException) { throw Invalid("use a codificação UTF-8"); }
            bom = body.StartsWith("\uFEFF",StringComparison.Ordinal);
            if (bom) body = body.Substring(1);
            eol = body.Contains("\r\n") ? "\r\n" : "\n";
            foreach (string line in body.Replace("\r\n","\n").Split('\n'))
            {
                string s = line.Trim(' ','\t','\r');
                lines.Add(line);
                if (s.Length == 0 || s[0] == '#' || s[0] == ';' || (s[0]=='[' && s.EndsWith("]"))) continue;
                int pos = s.IndexOf('=');
                if (pos <= 0) throw Invalid("linha " + lines.Count);
                string key = s.Substring(0,pos).Trim(' ','\t','\r');
                string value = s.Substring(pos+1).Trim(' ','\t','\r');
                if (key.Length == 0 || value.Length == 0 || Codec.Utf8.GetByteCount(value)>255 ||
                    value.Any(c => c < 32 || c == 127) || values.ContainsKey(key))
                    throw Invalid("linha " + lines.Count + " (" + key + ")");
                values.Add(key,value);
                rows.Add(key,lines.Count-1);
                order.Add(key);
            }
        }
        private InvalidDataException Invalid(string reason) =>
            new InvalidDataException("Revise " + label + " antes de continuar. " + reason + ".");

        internal static void ValidateBundle(byte[][] data)
        {
            var settings = new Preferences(data[Layout.Settings],Layout.Settings);
            var en = new Preferences(data[Layout.English],Layout.English);
            var pt = new Preferences(data[Layout.Portuguese],Layout.Portuguese);
            if (en.order.Count == 0 || en.order.Count != pt.order.Count ||
                en.order.Any(k => !pt.values.ContainsKey(k) ||
                    en.values[k].Contains("{cash}") != pt.values[k].Contains("{cash}")))
                throw new InvalidDataException("Os idiomas têm chaves ou campos de pagamento diferentes.");
            settings.ValidateSettings();
        }

        private void ValidateSettings()
        {
            RequireOne("Language","auto","en","pt","pt-BR");
            RequireOne("Unlock","welcome","dealer","boobie");
            RequireOne("Guests","all","men");
            foreach (string key in new[]{"PhoneTile","BlockWithJason","DirectExtras","TipsForGroup",
                                          "TipsForPrivate","RequireClimax","Diagnostics"}) RequireOne(key,"true","false");
            int min = Number("TipMin",1,100000);
            Number("TipMax",min,100000);
            Number("TipSeconds",1,600);
            Number("PrivateFee",1,1000000);
            Number("ExtraFee",1,1000000);
            foreach (var key in ClubFees)
                if (values.ContainsKey(key)) Number(key,1,1000000);
            Number("PrivateSeconds",10,900);
            Number("MinExtraSeconds",0,3600);
            Number("HugSeconds",1,60);
            Number("KissSeconds",1,60);
            Number("OfferCooldownSeconds",0,3600);
            Number("LeaveGraceSeconds",0,10);
            Number("AcceptancePercent",0,100);
        }
        private void RequireOne(string key, params string[] allowed)
        {
            if (!values.ContainsKey(key) || !allowed.Contains(values[key]))
                throw Invalid("valores aceitos para " + key + " = " + String.Join(", ",allowed));
        }
        private int Number(string key, int min, int max)
        {
            int found;
            if (!values.ContainsKey(key) ||
                !Int32.TryParse(values[key],NumberStyles.None,CultureInfo.InvariantCulture,out found) ||
                found < min || found > max) throw Invalid(key + " deve estar entre " + min + " e " + max);
            return found;
        }

        // The player may deliberately keep the original 4/5. Equality with
        // an old default does not authorize changing explicit contact times.
        private static bool KeepDuration(int index, string key) =>
            index==Layout.Settings && (key=="HugSeconds" || key=="KissSeconds");

        // Three-way merge (release it came from, user copy, new release).
        // Retain exact bytes for untouched user files when no migration is needed.
        internal static byte[] Merge(int index,byte[] baseline,byte[] local,byte[] incoming)
        {
            if (local == null || local.Length == 0) return incoming;
            bool pristine=baseline != null && baseline.SequenceEqual(local);
            if (pristine && index!=Layout.Settings) return incoming;
            var mine = new Preferences(local,index);
            var next = new Preferences(incoming,index);
            if (pristine && !mine.order.Any(key => ClubFees.Contains(key) ||
                (KeepDuration(index,key) && next.values.ContainsKey(key) && mine.values[key]!=next.values[key])))
                return incoming;
            var old = pristine ? mine : baseline == null ? null : new Preferences(baseline,index);
            bool changed=false;
            foreach (string key in mine.order)
            {
                int row=mine.rows[key];
                if (index==Layout.Settings && ClubFees.Contains(key))
                {
                    mine.Number(key,1,1000000);
                    continue;
                }
                if (!next.values.ContainsKey(key))
                {
                    if (old == null || !old.values.ContainsKey(key))
                        throw mine.Invalid("chave desconhecida " + key);
                    mine.lines[row]="# " + mine.lines[row];
                    changed=true;
                    continue;
                }
                string original;
                if (!KeepDuration(index,key) && old != null && old.values.TryGetValue(key,out original) &&
                    original == mine.values[key] && original != next.values[key])
                {
                    string line = mine.lines[row];
                    mine.lines[row]=line.Substring(0,line.IndexOf('=')+1) + next.values[key];
                    changed=true;
                }
                if (index > Layout.Settings && mine.values[key].Contains("{cash}") != next.values[key].Contains("{cash}") &&
                    (old == null || !old.values.ContainsKey(key) || old.values[key] != mine.values[key]))
                    throw mine.Invalid("confira o campo {cash} em " + key);
            }
            var missing = next.order.Where(key => !mine.values.ContainsKey(key)).ToArray();
            if (missing.Length != 0)
            {
                mine.lines.Add("# Work Issues");
                foreach (var key in missing) mine.lines.Add(next.lines[next.rows[key]]);
                mine.lines.Add("");
                changed = true;
            }
            if (!changed) return local;
            string merged = (mine.bom ? "\uFEFF" : "") + String.Join(mine.eol,mine.lines);
            return Codec.Utf8.GetBytes(merged);
        }
    }
}
