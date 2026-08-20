#include "pch.h"
#include "JsonUtil.h"

namespace Json
{
	Value Value::MakeObject() { Value v; v.m_type = Type::Object; return v; }
	Value Value::MakeArray() { Value v; v.m_type = Type::Array; return v; }
	Value Value::MakeString(const CString& s) { Value v; v.m_type = Type::String; v.m_string = s; return v; }
	Value Value::MakeNumber(double n) { Value v; v.m_type = Type::Number; v.m_number = n; return v; }
	Value Value::MakeBool(bool b) { Value v; v.m_type = Type::Bool; v.m_bool = b; return v; }

	bool Value::Has(const CString& key) const
	{
		for (const auto& m : m_members)
			if (m.first == key) return true;
		return false;
	}

	const Value& Value::Get(const CString& key) const
	{
		static const Value s_nullValue;
		for (const auto& m : m_members)
			if (m.first == key) return m.second;
		return s_nullValue;
	}

	void Value::Set(const CString& key, const Value& v)
	{
		if (m_type == Type::Null)
			m_type = Type::Object;
		for (auto& m : m_members)
		{
			if (m.first == key)
			{
				m.second = v;
				return;
			}
		}
		m_members.push_back({ key, v });
	}

	size_t Value::Size() const
	{
		if (m_type == Type::Array) return m_items.size();
		if (m_type == Type::Object) return m_members.size();
		return 0;
	}

	const Value& Value::At(size_t index) const
	{
		static const Value s_nullValue;
		if (index < m_items.size()) return m_items[index];
		return s_nullValue;
	}

	void Value::Append(const Value& v)
	{
		if (m_type == Type::Null)
			m_type = Type::Array;
		m_items.push_back(v);
	}

	CString Value::AsString(const CString& def) const { return m_type == Type::String ? m_string : def; }
	double Value::AsNumber(double def) const { return m_type == Type::Number ? m_number : def; }
	bool Value::AsBool(bool def) const { return m_type == Type::Bool ? m_bool : def; }
}

namespace
{
	struct Parser
	{
		const CString& s;
		int pos = 0;
		int len;
		bool failed = false;
		CString error;

		explicit Parser(const CString& str) : s(str), len(str.GetLength()) {}

		void SkipWs()
		{
			while (pos < len)
			{
				TCHAR c = s[pos];
				if (c == _T(' ') || c == _T('\t') || c == _T('\n') || c == _T('\r'))
					++pos;
				else
					break;
			}
		}

		TCHAR Peek() const { return pos < len ? s[pos] : 0; }

		void Fail(const CString& msg)
		{
			if (!failed)
			{
				failed = true;
				error.Format(_T("%s at position %d"), (LPCTSTR)msg, pos);
			}
		}

		bool ParseValue(Json::Value& out)
		{
			SkipWs();
			if (failed) return false;
			TCHAR c = Peek();
			if (c == _T('{')) return ParseObject(out);
			if (c == _T('[')) return ParseArray(out);
			if (c == _T('"'))
			{
				CString str;
				if (!ParseString(str)) return false;
				out = Json::Value::MakeString(str);
				return true;
			}
			if (c == _T('t') || c == _T('f')) return ParseBoolLiteral(out);
			if (c == _T('n')) return ParseNullLiteral(out);
			if (c == _T('-') || (c >= _T('0') && c <= _T('9')))
			{
				double n;
				if (!ParseNumber(n)) return false;
				out = Json::Value::MakeNumber(n);
				return true;
			}
			Fail(_T("Unexpected character"));
			return false;
		}

		bool ParseObject(Json::Value& out)
		{
			out = Json::Value::MakeObject();
			++pos; // consume '{'
			SkipWs();
			if (Peek() == _T('}')) { ++pos; return true; }
			for (;;)
			{
				SkipWs();
				if (Peek() != _T('"')) { Fail(_T("Expected string key")); return false; }
				CString key;
				if (!ParseString(key)) return false;
				SkipWs();
				if (Peek() != _T(':')) { Fail(_T("Expected ':'")); return false; }
				++pos;
				Json::Value val;
				if (!ParseValue(val)) return false;
				out.Set(key, val);
				SkipWs();
				TCHAR c = Peek();
				if (c == _T(',')) { ++pos; continue; }
				if (c == _T('}')) { ++pos; break; }
				Fail(_T("Expected ',' or '}'"));
				return false;
			}
			return true;
		}

		bool ParseArray(Json::Value& out)
		{
			out = Json::Value::MakeArray();
			++pos; // consume '['
			SkipWs();
			if (Peek() == _T(']')) { ++pos; return true; }
			for (;;)
			{
				Json::Value val;
				if (!ParseValue(val)) return false;
				out.Append(val);
				SkipWs();
				TCHAR c = Peek();
				if (c == _T(',')) { ++pos; continue; }
				if (c == _T(']')) { ++pos; break; }
				Fail(_T("Expected ',' or ']'"));
				return false;
			}
			return true;
		}

		bool ParseString(CString& out)
		{
			out.Empty();
			++pos; // consume opening quote
			for (;;)
			{
				if (pos >= len) { Fail(_T("Unterminated string")); return false; }
				TCHAR c = s[pos];
				if (c == _T('"')) { ++pos; return true; }
				if (c == _T('\\'))
				{
					++pos;
					if (pos >= len) { Fail(_T("Unterminated escape")); return false; }
					TCHAR e = s[pos];
					switch (e)
					{
					case _T('"'): out += _T('"'); break;
					case _T('\\'): out += _T('\\'); break;
					case _T('/'): out += _T('/'); break;
					case _T('b'): out += _T('\b'); break;
					case _T('f'): out += _T('\f'); break;
					case _T('n'): out += _T('\n'); break;
					case _T('r'): out += _T('\r'); break;
					case _T('t'): out += _T('\t'); break;
					case _T('u'):
					{
						if (pos + 4 >= len) { Fail(_T("Truncated \\u escape")); return false; }
						CString hex = s.Mid(pos + 1, 4);
						long code = _tcstol(hex, nullptr, 16);
						out += (TCHAR)code;
						pos += 4;
						break;
					}
					default:
						Fail(_T("Unknown escape sequence"));
						return false;
					}
					++pos;
				}
				else
				{
					out += c;
					++pos;
				}
			}
		}

		bool ParseNumber(double& out)
		{
			int start = pos;
			if (Peek() == _T('-')) ++pos;
			while (pos < len && s[pos] >= _T('0') && s[pos] <= _T('9')) ++pos;
			if (pos < len && s[pos] == _T('.'))
			{
				++pos;
				while (pos < len && s[pos] >= _T('0') && s[pos] <= _T('9')) ++pos;
			}
			if (pos < len && (s[pos] == _T('e') || s[pos] == _T('E')))
			{
				++pos;
				if (pos < len && (s[pos] == _T('+') || s[pos] == _T('-'))) ++pos;
				while (pos < len && s[pos] >= _T('0') && s[pos] <= _T('9')) ++pos;
			}
			if (pos == start) { Fail(_T("Invalid number")); return false; }
			CString numStr = s.Mid(start, pos - start);
			out = _tcstod(numStr, nullptr);
			return true;
		}

		bool ParseBoolLiteral(Json::Value& out)
		{
			if (s.Mid(pos, 4) == _T("true")) { out = Json::Value::MakeBool(true); pos += 4; return true; }
			if (s.Mid(pos, 5) == _T("false")) { out = Json::Value::MakeBool(false); pos += 5; return true; }
			Fail(_T("Invalid literal"));
			return false;
		}

		bool ParseNullLiteral(Json::Value& out)
		{
			if (s.Mid(pos, 4) == _T("null")) { out = Json::Value(); pos += 4; return true; }
			Fail(_T("Invalid literal"));
			return false;
		}
	};

	CString EscapeJsonString(const CString& s)
	{
		CString out;
		for (int i = 0; i < s.GetLength(); ++i)
		{
			TCHAR c = s[i];
			switch (c)
			{
			case _T('"'): out += _T("\\\""); break;
			case _T('\\'): out += _T("\\\\"); break;
			case _T('\n'): out += _T("\\n"); break;
			case _T('\r'): out += _T("\\r"); break;
			case _T('\t'): out += _T("\\t"); break;
			default:
				if (c < 0x20)
				{
					CString esc;
					esc.Format(_T("\\u%04x"), (int)c);
					out += esc;
				}
				else
				{
					out += c;
				}
			}
		}
		return out;
	}

	CString IndentStr(int level) { return CString(_T(' '), level * 2); }

	void StringifyValue(const Json::Value& v, CString& out, int indent)
	{
		using Json::Type;
		switch (v.GetType())
		{
		case Type::Null:
			out += _T("null");
			break;
		case Type::Bool:
			out += v.AsBool() ? _T("true") : _T("false");
			break;
		case Type::Number:
		{
			double n = v.AsNumber();
			CString numStr;
			if (n == static_cast<double>(static_cast<long long>(n)))
				numStr.Format(_T("%lld"), static_cast<long long>(n));
			else
				numStr.Format(_T("%g"), n);
			out += numStr;
			break;
		}
		case Type::String:
			out += _T("\"");
			out += EscapeJsonString(v.AsString());
			out += _T("\"");
			break;
		case Type::Array:
			if (v.Size() == 0) { out += _T("[]"); break; }
			out += _T("[\n");
			for (size_t i = 0; i < v.Size(); ++i)
			{
				out += IndentStr(indent + 1);
				StringifyValue(v.At(i), out, indent + 1);
				if (i + 1 < v.Size()) out += _T(",");
				out += _T("\n");
			}
			out += IndentStr(indent);
			out += _T("]");
			break;
		case Type::Object:
			if (v.Members().empty()) { out += _T("{}"); break; }
			out += _T("{\n");
			for (size_t i = 0; i < v.Members().size(); ++i)
			{
				const auto& member = v.Members()[i];
				out += IndentStr(indent + 1);
				out += _T("\"");
				out += EscapeJsonString(member.first);
				out += _T("\": ");
				StringifyValue(member.second, out, indent + 1);
				if (i + 1 < v.Members().size()) out += _T(",");
				out += _T("\n");
			}
			out += IndentStr(indent);
			out += _T("}");
			break;
		}
	}
}

bool Json::Parse(const CString& text, Value& out, CString& errorMsg)
{
	Parser p(text);
	bool ok = p.ParseValue(out);
	if (!ok || p.failed)
	{
		errorMsg = p.error.IsEmpty() ? CString(_T("JSON parse error")) : p.error;
		return false;
	}
	return true;
}

CString Json::Stringify(const Value& v)
{
	CString out;
	StringifyValue(v, out, 0);
	return out;
}
