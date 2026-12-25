%define __os_install_post %{nil}
%define debug_package %{nil}
Name:       harbour-quietude
Summary:    Battery, listening mode and equaliser of Bose earbuds
Version:    0.7.0
Release:    1
License:    MIT
Requires:   sailfishsilica-qt5
Requires:   libsailfishapp

%description
Shows the battery of Bose QuietComfort Ultra Earbuds (2nd Gen) and sets their
listening mode, equaliser and touch shortcuts over Bluetooth, without the Bose application.

# build.sh compiles the application and stages its files in build/root.
%install
rm -rf %{buildroot}
mkdir -p %{buildroot}
cp -a %{_sourcedir}/build/root/. %{buildroot}/

%files
%{_bindir}/%{name}
%{_datadir}/%{name}
%{_datadir}/applications/%{name}.desktop
%{_datadir}/icons/hicolor/*/apps/%{name}.png
