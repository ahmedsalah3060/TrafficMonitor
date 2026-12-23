#pragma once
class CFilePathHelper
{
public:
	CFilePathHelper(const wstring& file_path);
	CFilePathHelper(){}
	~CFilePathHelper();

	void SetFilePath(const wstring& file_path) { m_file_path = file_path; }

	wstring GetFileExtension(bool upper = false, bool width_dot = false) const;
	wstring GetFileName() const;
	wstring GetFileNameWithoutExtension() const;
	wstring GetFolderName() const;
	wstring GetDir() const;
	wstring GetParentDir() const;
	wstring GetFilePath() const { return m_file_path; }
	const wstring& ReplaceFileExtension(const wchar_t* new_extension);
    wstring GetFilePathWithoutExtension() const;
protected:
	wstring m_file_path;
};

