#pragma once
class CWinVersionHelper
{
public:
	CWinVersionHelper();
	~CWinVersionHelper();

	bool IsWindows11OrLater() const;
	bool IsWindows10FallCreatorOrLater() const;
	bool IsWindows7() const;
	bool IsWindows8Or8point1() const;
    bool IsWindows8Point1OrLater() const;
    bool IsWindows8OrLater() const;
    bool IsWindows10OrLater() const;
	bool IsWine() const;

	int GetMajorVersion() const { return m_major_version; }
	int GetMinorVersion() const { return m_minor_version; }
	int GetBuildNumber() const { return m_build_number; }
protected:
	int m_major_version{};
	int m_minor_version{};
	int m_build_number{};
	bool m_is_wine{};
};
