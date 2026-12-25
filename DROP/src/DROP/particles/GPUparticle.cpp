//#include "DROP/particles/particle.h"
//
//void EmitParticles(ParticleEmitter& particleEmitter)
//{
//	for (uint32_t i = 0; i < particleEmitter.particleToEmitEachTime; i++)
//	{
//		particleEmitter.lastIndex++;
//		if (particleEmitter.lastIndex >= particleEmitter.numberOfParticles)
//		{
//			particleEmitter.lastIndex = 0;
//		}
//
//		GPUParticle& particle = particleEmitter.particles[particleEmitter.lastIndex];
//		ParticleStartValues& spawningValues = particleEmitter.spawningValues;
//
//		particle.age = 0.0f;
//		particle.isActive = true;
//
//		particle.position = spawningValues.spawningSurface.RandomPointOnSurface();
//
//		particle.lifeTime = spawningValues.lifeTime * RandomBetween0and1();
//
//		particle.startsize = spawningValues.startsize;
//		particle.endsize = spawningValues.endsize;
//		particle.startSpeed = spawningValues.startSpeed;
//		particle.endSpeed = spawningValues.endSpeed;
//		particle.startColor = spawningValues.startColor;
//		particle.endColor = spawningValues.endColor;
//
//		particle.textureID = spawningValues.textureID;
//	}
//}
//
//void UpdateParticles(
//	GPUParticle* const particles
//	, uint32_t size
//	, const float deltaTime
//){
//	for (uint32_t i = 0; i < size; i++) {
//		GPUParticle& particle = particles[i];
//		
//		if (!particle.isActive) {
//			continue;
//		}
//
//		particle.age += deltaTime;
//
//		if (particle.age > particle.lifeTime) {
//			particle.isActive = false;
//			continue;
//		}
//
//		//particle.position += (particle.speed * deltaTime);
//		particle.position = particle.position + (particle.speed * deltaTime);
//
//		particle.lerpFactor = particle.age / particle.lifeTime;
//		particle.size = particle.startsize + particle.lerpFactor * (particle.endsize - particle.startsize);
//		particle.speed = particle.startSpeed + particle.lerpFactor * (particle.endSpeed - particle.startSpeed);
//		particle.color = particle.startColor + particle.lerpFactor * (particle.endColor - particle.startColor);
//	}
//}