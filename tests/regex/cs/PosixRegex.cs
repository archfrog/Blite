using System;
using System.Text;
using System.Text.RegularExpressions;

namespace BriefLite.Highlighting
{
    /// <summary>Converts the POSIX extended regular expressions used by nano to .NET syntax.</summary>
    public static class PosixRegex
    {
        private static readonly TimeSpan MatchTimeout = TimeSpan.FromMilliseconds(250);

        /// <summary>Escape letters that mean something in .NET; other escaped letters are taken literally.</summary>
        private const string DotNetEscapes = "abBtrvfnedDwWsSpPxucAzZG";

        /// <summary>Compiles a nano pattern; returns null if .NET cannot use it.</summary>
        public static Regex? Compile(string pattern, bool ignoreCase)
        {
            RegexOptions options = RegexOptions.CultureInvariant;
            if (ignoreCase)
            {
                options |= RegexOptions.IgnoreCase;
            }
            try
            {
                return new Regex(Convert(pattern), options, MatchTimeout);
            }
            catch (ArgumentException)
            {
                return null;
            }
        }

        public static string Convert(string pattern)
        {
            var output = new StringBuilder();
            int depth = 0;
            int i = 0;
            while (i < pattern.Length)
            {
                char c = pattern[i];
                if (c == '(')
                {
                    depth++;
                    if (string.CompareOrdinal(pattern, i, "(?P<", 0, 4) == 0)
                    {
                        output.Append("(?<"); // Go/Python-style named group
                        i += 4;
                    }
                    else
                    {
                        output.Append(c);
                        i++;
                    }
                }
                else if (c == ')')
                {
                    if (depth == 0)
                    {
                        output.Append("\\)"); // an unmatched ")" is literal in POSIX
                    }
                    else
                    {
                        depth--;
                        output.Append(c);
                    }
                    i++;
                }
                else if (c == '\\' && i + 1 < pattern.Length)
                {
                    output.Append(ConvertEscape(pattern[i + 1]));
                    i += 2;
                }
                else if (c == '[')
                {
                    i = ConvertBracketExpression(pattern, i, output);
                }
                else
                {
                    output.Append(c);
                    i++;
                }
            }
            return output.ToString();
        }

        private static string ConvertEscape(char escaped)
        {
            if (escaped == '<' || escaped == '>')
            {
                return "\\b";
            }
            if (escaped == '`')
            {
                return "\\G"; // start of the searched text
            }
            if (escaped == '\'')
            {
                return "\\z";
            }
            if (char.IsDigit(escaped))
            {
                return "\\" + escaped; // back-reference
            }
            if ((char.IsLetter(escaped) || escaped == '_') && DotNetEscapes.IndexOf(escaped) < 0)
            {
                return escaped.ToString();
            }
            return "\\" + escaped;
        }

        /// <summary>
        /// Converts a bracket expression starting at <paramref name="start"/>;
        /// returns the index after it. In POSIX a backslash inside brackets is literal.
        /// </summary>
        private static int ConvertBracketExpression(string pattern, int start, StringBuilder output)
        {
            int i = start + 1;
            var set = new StringBuilder("[");
            if (i < pattern.Length && pattern[i] == '^')
            {
                set.Append('^');
                i++;
            }
            if (i < pattern.Length && pattern[i] == ']')
            {
                set.Append("\\]");
                i++;
            }
            while (i < pattern.Length)
            {
                char c = pattern[i];
                if (c == ']')
                {
                    output.Append(set).Append(']');
                    return i + 1;
                }
                if (c == '[' && i + 1 < pattern.Length && (pattern[i + 1] == ':' || pattern[i + 1] == '=' || pattern[i + 1] == '.'))
                {
                    char kind = pattern[i + 1];
                    int end = pattern.IndexOf(kind.ToString() + "]", i + 2, StringComparison.Ordinal);
                    if (end >= 0)
                    {
                        string name = pattern.Substring(i + 2, end - i - 2);
                        set.Append(kind == ':' ? CharacterClass(name) : Regex.Escape(name));
                        i = end + 2;
                        continue;
                    }
                }
                if (c == '\\' || c == '[' || c == '^')
                {
                    set.Append('\\');
                }
                set.Append(c);
                i++;
            }
            // No closing bracket: the "[" is literal.
            output.Append("\\[");
            return start + 1;
        }

        private static string CharacterClass(string name)
        {
            switch (name)
            {
                case "alpha":
                    return "\\p{L}";
                case "digit":
                    return "0-9";
                case "alnum":
                    return "\\p{L}\\p{Nd}";
                case "upper":
                    return "\\p{Lu}";
                case "lower":
                    return "\\p{Ll}";
                case "space":
                    return "\\s";
                case "blank":
                    return " \\t";
                case "punct":
                    return "\\p{P}\\p{S}";
                case "xdigit":
                    return "0-9A-Fa-f";
                case "cntrl":
                    return "\\p{Cc}";
                case "print":
                    return "\\P{Cc}";
                case "graph":
                    return "\\p{L}\\p{M}\\p{N}\\p{P}\\p{S}";
                case "word":
                case "<":
                case ">":
                    return "\\w";
                default:
                    return "";
            }
        }
    }
}
