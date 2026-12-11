# Maintainer: Saeed Badreldin <https://github.com/helwan-linux>
# Project: Helwan Linux System Fetch Tool

pkgname=helfetch
pkgver=2.0.0
pkgrel=1
pkgdesc="A fast, beautiful system information tool written in C and x86_64 Assembly for Helwan Linux"
arch=('x86_64')
url="https://github.com/helwan-linux/fetch"
license=('GPL3')
depends=('glibc')
optdepends=('hwdata: human-readable GPU model names')
makedepends=('gcc' 'nasm' 'make' 'git')
source=("${pkgname}::git+${url}.git")
sha256sums=('SKIP')

build() {
    local dir
    dir=$(dirname "$(find "${srcdir}/${pkgname}" -name Makefile | head -n 1)")
    [ -n "$dir" ] || { echo "ERROR: Makefile not found"; exit 1; }
    make -C "$dir" clean
    make -C "$dir"
}

package() {
    local dir
    dir=$(dirname "$(find "${srcdir}/${pkgname}" -name Makefile | head -n 1)")
    make -C "$dir" DESTDIR="${pkgdir}" PREFIX=/usr install
}
