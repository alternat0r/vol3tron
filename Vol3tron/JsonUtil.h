#pragma once

#include <afxstr.h>
#include <vector>
#include <utility>

// A small, self-contained JSON reader/writer - just enough to handle the
// plugin catalog and the local plugin manifest. Not a general-purpose JSON
// library (no comments, no bigint, minimal \u handling), deliberately, to
// avoid vendoring a third-party dependency into a statically-linked,
// size-optimized executable for two simple, well-known schemas.
namespace Json
{
	enum class Type
	{
		Null,
		Bool,
		Number,
		String,
		Array,
		Object
	};

	class Value
	{
	public:
		Value() : m_type(Type::Null) {}

		static Value MakeObject();
		static Value MakeArray();
		static Value MakeString(const CString& s);
		static Value MakeNumber(double n);
		static Value MakeBool(bool b);

		Type GetType() const { return m_type; }
		bool IsNull() const { return m_type == Type::Null; }
		bool IsObject() const { return m_type == Type::Object; }
		bool IsArray() const { return m_type == Type::Array; }

		// Object accessors. Get() returns a null Value if the key is absent.
		bool Has(const CString& key) const;
		const Value& Get(const CString& key) const;
		void Set(const CString& key, const Value& v);

		// Array accessors.
		size_t Size() const;
		const Value& At(size_t index) const;
		void Append(const Value& v);

		// Scalar accessors, with a fallback for the wrong/missing type.
		CString AsString(const CString& def = _T("")) const;
		double AsNumber(double def = 0.0) const;
		bool AsBool(bool def = false) const;

		const std::vector<std::pair<CString, Value>>& Members() const { return m_members; }
		const std::vector<Value>& Items() const { return m_items; }

	private:
		Type m_type;
		CString m_string;
		double m_number = 0.0;
		bool m_bool = false;
		std::vector<Value> m_items;
		std::vector<std::pair<CString, Value>> m_members;
	};

	// Parses JSON text into a Value tree. Returns false and fills errorMsg
	// on malformed input (out is left as whatever was parsed so far).
	bool Parse(const CString& text, Value& out, CString& errorMsg);

	// Serializes a Value tree back to indented JSON text.
	CString Stringify(const Value& v);
}
