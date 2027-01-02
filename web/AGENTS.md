# Web repository guidelines

- Add Storybook coverage for every new game component and feature. Use seeded fixtures and show the visible states and primary interactions, including compact layouts when they differ.
- Add to an existing story when it covers the same surface. For features driven by the Worker or Discord, use representative fixtures or a simulated integration in the story.
- Build Storybook with `npm --prefix web/client run storybook:build` and verify the new stories along with the relevant application checks.
