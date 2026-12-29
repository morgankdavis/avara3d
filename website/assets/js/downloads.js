(() => {
    "use strict";

    const r2DownloadsBaseByHost = {
        "staging.avara3d.net":
            "https://cdn.avara3d.net/staging/downloads/",
        "avara3d.net":
            "https://cdn.avara3d.net/production/downloads/"
    };

    const downloadsBase =
        r2DownloadsBaseByHost[window.location.hostname] ||
        new URL("downloads/", window.location.href).href;

    document
        .querySelectorAll("[data-download-checksum]")
        .forEach((link) => {
            const channel = link.dataset.downloadChecksum;

            link.href = new URL(
                `${channel}/SHA256SUMS`,
                downloadsBase
            ).href;
        });

    document
        .querySelectorAll("[data-download-channel]")
        .forEach((panel) => {
            void loadDownloadChannel(panel);
        });

    async function loadDownloadChannel(panel) {
        const channel = panel.dataset.downloadChannel;
        const summary = panel.querySelector("[data-download-summary]");

        if (!channel || !summary) {
            return;
        }

        const manifestUrl = new URL(
            `${channel}/downloads.json`,
            downloadsBase
        );

        try {
            const options = { cache: "no-store" };
            let response = await fetch(manifestUrl, options);

            // Stable and preview downloads are published separately from the website.
            if (response.status === 404) {
                response = await fetch(new URL("manifest.json", manifestUrl), options);
            }

            if (!response.ok) {
                throw new Error(
                    `Manifest request failed with status ${response.status}`
                );
            }

            const manifest = await response.json();

            if (
                manifest.channel !== channel ||
                !manifest.packages ||
                typeof manifest.packages !== "object"
            ) {
                throw new Error("Invalid downloads manifest");
            }

            renderSummary(summary, manifest);

            panel
                .querySelectorAll("[data-download-platform]")
                .forEach((row) => {
                    const platform = row.dataset.downloadPlatform;
                    const link = row.querySelector("[data-download-link]");
                    const packageInfo = manifest.packages[platform];

                    if (!link) {
                        return;
                    }

                    if (!isValidPackage(packageInfo)) {
                        markUnavailable(link);
                        return;
                    }

                    const packageUrl = new URL(
                        packageInfo.filename,
                        manifestUrl
                    );

                    link.href = packageUrl.href;
                    link.download = packageInfo.filename;
                    link.textContent =
                        `Download · ${formatBytes(packageInfo.size)}`;
                    link.title = `SHA-256: ${packageInfo.sha256}`;
                    link.removeAttribute("aria-disabled");
                });
        } catch (error) {
            summary.textContent = "Not yet published";

            panel
                .querySelectorAll("[data-download-link]")
                .forEach(markUnavailable);

            console.warn(
                `Could not load ${channel} downloads manifest:`,
                error
            );
        }
    }

    function isValidPackage(packageInfo) {
        return (
            packageInfo &&
            typeof packageInfo.filename === "string" &&
            /^[A-Za-z0-9._-]+$/.test(packageInfo.filename) &&
            typeof packageInfo.sha256 === "string"
        );
    }

    function markUnavailable(link) {
        link.removeAttribute("href");
        link.removeAttribute("download");
        link.removeAttribute("title");
        link.setAttribute("aria-disabled", "true");
        link.textContent = "Not available";
    }

    function renderSummary(summary, manifest) {
        const parts = [];

        if (
            typeof manifest.version === "string" &&
            /^\d+\.\d+\.\d+$/.test(manifest.version)
        ) {
            parts.push(`v${manifest.version}`);
        }

        const buildNumber = Number.isInteger(manifest.buildNumber)
            ? manifest.buildNumber
            : Number.isInteger(manifest.pipelineIid)
                ? manifest.pipelineIid
                : null;

        if (buildNumber !== null) {
            parts.push(`build ${buildNumber}`);
        }

        summary.replaceChildren();

        if (parts.length > 0) {
            summary.append(
                document.createTextNode(parts.join(" · "))
            );
        }

        const shortCommit =
            typeof manifest.shortCommit === "string"
                ? manifest.shortCommit
                : "";

        const commit =
            typeof manifest.commit === "string"
                ? manifest.commit
                : "";

        if (shortCommit) {
            if (parts.length > 0) {
                summary.append(
                    document.createTextNode(" · ")
                );
            }

            if (/^[0-9a-f]{40}$/i.test(commit)) {
                const branch =
                    typeof manifest.branch === "string" && manifest.branch
                        ? manifest.branch
                        : manifest.channel;

                const link = document.createElement("a");

                link.className = "download-commit-link";
                link.href =
                    `https://gitlab.mkd.net/a3d/avara3d/-/tree/${encodeURIComponent(commit)}`;
                link.textContent = shortCommit;
                link.title =
                    `View ${branch} @ ${commit.slice(0, 12)} in GitLab`;
                link.target = "_blank";
                link.rel = "noopener noreferrer";

                summary.append(link);
            }
            else {
                summary.append(
                    document.createTextNode(shortCommit)
                );
            }
        }

        if (!summary.hasChildNodes()) {
            summary.textContent =
                manifest.publicLabel || manifest.channel;
        }
    }

    function formatBytes(byteCount) {
        if (!Number.isFinite(byteCount) || byteCount < 0) {
            return "package";
        }

        if (byteCount < 1024) {
            return `${byteCount} B`;
        }

        const units = ["KB", "MB", "GB"];
        let value = byteCount / 1024;
        let unit = units[0];

        for (let index = 1;
             index < units.length && value >= 1024;
             ++index) {

            value /= 1024;
            unit = units[index];
        }

        const precision = value >= 100 ? 0 : 1;
        return `${value.toFixed(precision)} ${unit}`;
    }
})();
