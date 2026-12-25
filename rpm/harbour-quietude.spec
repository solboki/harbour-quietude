# Quiétude: Bose earbuds control for Sailfish OS.
#
# Built by .github/workflows/build-rpm.yml with the Sailfish SDK, or on a
# phone with the build packages installed: sh build.sh

Name:       harbour-quietude
Summary:    Battery, listening mode and equaliser of Bose earbuds
Version:    0.7.0
Release:    1
Group:      Applications/Multimedia
License:    MIT
URL:        https://github.com/solboki/harbour-quietude
Source0:    %{name}-%{version}.tar.bz2

Requires:   sailfishsilica-qt5 >= 0.10.9
Requires:   libsailfishapp

BuildRequires:  pkgconfig(sailfishapp) >= 1.0.2
BuildRequires:  pkgconfig(Qt5Core)
BuildRequires:  pkgconfig(Qt5DBus)
BuildRequires:  pkgconfig(Qt5Qml)
BuildRequires:  pkgconfig(Qt5Quick)
BuildRequires:  qt5-qttools-linguist

%description
Shows the battery of Bose QuietComfort Ultra Earbuds (2nd Gen) and sets their
listening mode, equaliser and touch shortcuts over Bluetooth, without the Bose application.

%prep
%setup -q -n %{name}-%{version}

%build
QMAKE=$(command -v qmake || echo /usr/lib/qt5/bin/qmake)
$QMAKE CONFIG+=release harbour-quietude.pro
make %{?_smp_mflags}

%install
rm -rf %{buildroot}
make install INSTALL_ROOT=%{buildroot}

%files
%defattr(-,root,root,-)
%license LICENSE
%{_bindir}/%{name}
%{_datadir}/%{name}
%{_datadir}/applications/%{name}.desktop
%{_datadir}/icons/hicolor/*/apps/%{name}.png

%changelog
* Fri Dec 25 2026 Boris Solodki <solboki@solodki.fr> - 0.7.0-1
- First public version: battery, listening modes, custom modes, equaliser (optionally one per mode), touch shortcuts
