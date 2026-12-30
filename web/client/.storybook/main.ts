import type { StorybookConfig } from "@storybook/react-vite";

const config: StorybookConfig = {
  stories: ["../stories/*.stories.tsx"],
  framework: "@storybook/react-vite",
  staticDirs: [
    { from: "../../dist", to: "/site" },
    { from: "../../build/react-stories", to: "/seeded" },
  ],
};

export default config;
