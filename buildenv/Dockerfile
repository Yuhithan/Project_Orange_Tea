
FROM randomdude/gcc-cross-x86_64-elf

ENV DEBIAN_FRONTEND=noninteractive

# APT ASSETS

RUN apt-get update && apt-get upgrade -y && \
    apt-get install -y --no-install-recommends \
        curl \
        build-essential \
        grub-common \
        grub-pc-bin \
        xorriso \
        nasm \
        cmake \
        git \
        make \
        pkg-config \
        ca-certificates \
        qemu-system-x86 \
        mtools \
        python3 \
        python3-venv \
    && rm -rf /var/lib/apt/lists/*

# PYTHON TOOLS BUILD ASSETS

RUN python3 -m venv /opt/font-tools && \
    /opt/font-tools/bin/pip install --no-cache-dir Pillow

ENV PATH="/opt/font-tools/bin:${PATH}"

# Install Rust
#ENV RUSTUP_HOME=/root/.rustup
#ENV CARGO_HOME=/root/.cargo
#ENV PATH="/root/.cargo/bin:${PATH}"

#RUN curl --proto '=https' --tlsv1.2 -sSf https://sh.rustup.rs | \
#    sh -s -- -y --profile minimal --default-toolchain stable

# Install Rust components and target
#RUN rustup component add rust-src llvm-tools rustfmt clippy && \
#    rustup target add x86_64-unknown-none

# Set default toolchain
#RUN rustup default stable

# Environment directory
VOLUME ["/root/env"]
WORKDIR /root/env

CMD ["/bin/bash"]